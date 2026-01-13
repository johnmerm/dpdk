#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#include "api_server.h"
#include "packet_processor.h"
#include "flow_tracker.h"

static struct processor_context *global_ctx = NULL;
static pthread_t server_thread;
static int server_fd = -1;
static volatile int running = 0;

/* Send HTTP response */
static void
send_response(int client_fd, const char *status, const char *content_type, const char *body)
{
	char header[512];
	int header_len, body_len;

	body_len = strlen(body);
	header_len = snprintf(header, sizeof(header),
			      "HTTP/1.1 %s\r\n"
			      "Content-Type: %s\r\n"
			      "Content-Length: %d\r\n"
			      "Access-Control-Allow-Origin: *\r\n"
			      "Connection: close\r\n"
			      "\r\n",
			      status, content_type, body_len);

	write(client_fd, header, header_len);
	write(client_fd, body, body_len);
}

/* Handle stats endpoint */
static void
handle_stats(int client_fd)
{
	struct processor_stats stats;
	char json[1024];
	int len;

	processor_get_stats(global_ctx, &stats);

	len = snprintf(json, sizeof(json),
		       "{\n"
		       "  \"total_packets\": %lu,\n"
		       "  \"total_bytes\": %lu,\n"
		       "  \"tcp_packets\": %lu,\n"
		       "  \"udp_packets\": %lu,\n"
		       "  \"icmp_packets\": %lu,\n"
		       "  \"other_packets\": %lu,\n"
		       "  \"ipv4_packets\": %lu,\n"
		       "  \"ipv6_packets\": %lu,\n"
		       "  \"non_ip_packets\": %lu\n"
		       "}",
		       rte_atomic64_read(&stats.total_packets),
		       rte_atomic64_read(&stats.total_bytes),
		       rte_atomic64_read(&stats.tcp_packets),
		       rte_atomic64_read(&stats.udp_packets),
		       rte_atomic64_read(&stats.icmp_packets),
		       rte_atomic64_read(&stats.other_packets),
		       rte_atomic64_read(&stats.ipv4_packets),
		       rte_atomic64_read(&stats.ipv6_packets),
		       rte_atomic64_read(&stats.non_ip_packets));

	send_response(client_fd, "200 OK", "application/json", json);
}

/* Handle flows endpoint */
static void
handle_flows(int client_fd)
{
	struct flow_key keys[100];
	struct flow_stats stats[100];
	char json[8192];
	int count, len, offset;
	int i;

	count = flow_tracker_get_all(global_ctx->flow_tracker, keys, stats, 100);

	offset = snprintf(json, sizeof(json), "{\n  \"flows\": [\n");

	for (i = 0; i < count && offset < sizeof(json) - 200; i++) {
		len = snprintf(json + offset, sizeof(json) - offset,
			       "%s    {\n"
			       "      \"src_ip\": \"%u.%u.%u.%u\",\n"
			       "      \"dst_ip\": \"%u.%u.%u.%u\",\n"
			       "      \"src_port\": %u,\n"
			       "      \"dst_port\": %u,\n"
			       "      \"protocol\": %u,\n"
			       "      \"packets\": %lu,\n"
			       "      \"bytes\": %lu\n"
			       "    }",
			       (i > 0) ? ",\n" : "",
			       (keys[i].src_ip) & 0xFF,
			       (keys[i].src_ip >> 8) & 0xFF,
			       (keys[i].src_ip >> 16) & 0xFF,
			       (keys[i].src_ip >> 24) & 0xFF,
			       (keys[i].dst_ip) & 0xFF,
			       (keys[i].dst_ip >> 8) & 0xFF,
			       (keys[i].dst_ip >> 16) & 0xFF,
			       (keys[i].dst_ip >> 24) & 0xFF,
			       keys[i].src_port,
			       keys[i].dst_port,
			       keys[i].protocol,
			       stats[i].packets,
			       stats[i].bytes);
		offset += len;
	}

	offset += snprintf(json + offset, sizeof(json) - offset,
			   "\n  ],\n  \"count\": %d\n}\n", count);

	send_response(client_fd, "200 OK", "application/json", json);
}

/* Handle health endpoint */
static void
handle_health(int client_fd)
{
	const char *json = "{\"status\": \"healthy\", \"service\": \"netwatch-dpdk\"}";
	send_response(client_fd, "200 OK", "application/json", json);
}

/* Handle HTTP request */
static void
handle_request(int client_fd)
{
	char buffer[1024];
	ssize_t n;

	n = read(client_fd, buffer, sizeof(buffer) - 1);
	if (n <= 0) {
		close(client_fd);
		return;
	}

	buffer[n] = '\0';

	/* Parse request line */
	if (strncmp(buffer, "GET /api/stats", 14) == 0) {
		handle_stats(client_fd);
	} else if (strncmp(buffer, "GET /api/flows", 14) == 0) {
		handle_flows(client_fd);
	} else if (strncmp(buffer, "GET /api/health", 15) == 0) {
		handle_health(client_fd);
	} else if (strncmp(buffer, "GET /", 5) == 0) {
		const char *info = "{\"service\": \"NetWatch DPDK\", \"version\": \"1.0.0\"}";
		send_response(client_fd, "200 OK", "application/json", info);
	} else {
		const char *not_found = "{\"error\": \"Not found\"}";
		send_response(client_fd, "404 Not Found", "application/json", not_found);
	}

	close(client_fd);
}

/* Server thread function */
static void *
server_thread_func(void *arg)
{
	uint16_t port = *(uint16_t *)arg;
	struct sockaddr_in server_addr, client_addr;
	socklen_t client_len;
	int client_fd;

	/* Create socket */
	server_fd = socket(AF_INET, SOCK_STREAM, 0);
	if (server_fd < 0) {
		perror("socket");
		return NULL;
	}

	/* Set socket options */
	int opt = 1;
	setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

	/* Bind socket */
	memset(&server_addr, 0, sizeof(server_addr));
	server_addr.sin_family = AF_INET;
	server_addr.sin_addr.s_addr = INADDR_ANY;
	server_addr.sin_port = htons(port);

	if (bind(server_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
		perror("bind");
		close(server_fd);
		return NULL;
	}

	/* Listen for connections */
	if (listen(server_fd, 10) < 0) {
		perror("listen");
		close(server_fd);
		return NULL;
	}

	printf("DPDK API server listening on port %u\n", port);
	running = 1;

	/* Accept connections */
	while (running) {
		client_len = sizeof(client_addr);
		client_fd = accept(server_fd, (struct sockaddr *)&client_addr, &client_len);

		if (client_fd < 0) {
			if (running)
				perror("accept");
			continue;
		}

		handle_request(client_fd);
	}

	close(server_fd);
	return NULL;
}

/* Start API server */
int
api_server_start(struct processor_context *ctx, uint16_t port)
{
	static uint16_t server_port;

	global_ctx = ctx;
	server_port = port;

	if (pthread_create(&server_thread, NULL, server_thread_func, &server_port) != 0) {
		printf("Failed to create server thread\n");
		return -1;
	}

	/* Detach thread so it cleans up automatically */
	pthread_detach(server_thread);

	return 0;
}

/* Stop API server */
void
api_server_stop(void)
{
	running = 0;
	if (server_fd >= 0) {
		close(server_fd);
		server_fd = -1;
	}
}
