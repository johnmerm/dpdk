#include <stdio.h>
#include <rte_mbuf.h>
#include <rte_ether.h>
#include <rte_ip.h>
#include <rte_tcp.h>
#include <rte_udp.h>
#include <rte_icmp.h>
#include <rte_cycles.h>
#include <rte_malloc.h>

#include "packet_processor.h"
#include "flow_tracker.h"
#include "../common/shared_types.h"

/* Initialize processor context */
struct processor_context *
processor_init(void)
{
	struct processor_context *ctx;

	ctx = rte_zmalloc("processor_ctx", sizeof(*ctx), 0);
	if (ctx == NULL) {
		printf("Failed to allocate processor context\n");
		return NULL;
	}

	/* Initialize atomic counters */
	rte_atomic64_init(&ctx->stats.total_packets);
	rte_atomic64_init(&ctx->stats.total_bytes);
	rte_atomic64_init(&ctx->stats.tcp_packets);
	rte_atomic64_init(&ctx->stats.udp_packets);
	rte_atomic64_init(&ctx->stats.icmp_packets);
	rte_atomic64_init(&ctx->stats.other_packets);
	rte_atomic64_init(&ctx->stats.ipv4_packets);
	rte_atomic64_init(&ctx->stats.ipv6_packets);
	rte_atomic64_init(&ctx->stats.non_ip_packets);

	/* Initialize flow tracker */
	ctx->flow_tracker = flow_tracker_init(10000);
	if (ctx->flow_tracker == NULL) {
		rte_free(ctx);
		return NULL;
	}

	ctx->start_time = rte_get_timer_cycles();

	printf("Processor initialized\n");
	return ctx;
}

/* Process IPv4 packet */
static inline void
process_ipv4_packet(struct processor_context *ctx, struct rte_mbuf *pkt,
		    struct rte_ether_hdr *eth_hdr)
{
	struct rte_ipv4_hdr *ip_hdr;
	struct flow_key fkey = {0};
	uint32_t pkt_len = rte_pktmbuf_pkt_len(pkt);

	ip_hdr = rte_pktmbuf_mtod_offset(pkt, struct rte_ipv4_hdr *,
					 sizeof(struct rte_ether_hdr));

	rte_atomic64_inc(&ctx->stats.ipv4_packets);

	/* Extract flow information */
	fkey.src_ip = rte_be_to_cpu_32(ip_hdr->src_addr);
	fkey.dst_ip = rte_be_to_cpu_32(ip_hdr->dst_addr);
	fkey.protocol = ip_hdr->next_proto_id;

	/* Process based on protocol */
	switch (ip_hdr->next_proto_id) {
	case IPPROTO_TCP: {
		struct rte_tcp_hdr *tcp_hdr;
		tcp_hdr = (struct rte_tcp_hdr *)((uint8_t *)ip_hdr +
						 (ip_hdr->ihl * 4));
		fkey.src_port = rte_be_to_cpu_16(tcp_hdr->src_port);
		fkey.dst_port = rte_be_to_cpu_16(tcp_hdr->dst_port);
		rte_atomic64_inc(&ctx->stats.tcp_packets);
		break;
	}
	case IPPROTO_UDP: {
		struct rte_udp_hdr *udp_hdr;
		udp_hdr = (struct rte_udp_hdr *)((uint8_t *)ip_hdr +
						 (ip_hdr->ihl * 4));
		fkey.src_port = rte_be_to_cpu_16(udp_hdr->src_port);
		fkey.dst_port = rte_be_to_cpu_16(udp_hdr->dst_port);
		rte_atomic64_inc(&ctx->stats.udp_packets);
		break;
	}
	case IPPROTO_ICMP:
		rte_atomic64_inc(&ctx->stats.icmp_packets);
		break;
	default:
		rte_atomic64_inc(&ctx->stats.other_packets);
		break;
	}

	/* Update flow tracker */
	flow_tracker_update(ctx->flow_tracker, &fkey, pkt_len);

	/* Update global stats */
	rte_atomic64_add(&ctx->stats.total_bytes, pkt_len);
}

/* Process a burst of packets */
void
process_packets(struct processor_context *ctx, struct rte_mbuf **pkts, uint16_t nb_pkts)
{
	uint16_t i;
	struct rte_ether_hdr *eth_hdr;

	for (i = 0; i < nb_pkts; i++) {
		rte_atomic64_inc(&ctx->stats.total_packets);

		eth_hdr = rte_pktmbuf_mtod(pkts[i], struct rte_ether_hdr *);

		/* Check Ethernet type */
		uint16_t ether_type = rte_be_to_cpu_16(eth_hdr->ether_type);

		switch (ether_type) {
		case RTE_ETHER_TYPE_IPV4:
			process_ipv4_packet(ctx, pkts[i], eth_hdr);
			break;
		case RTE_ETHER_TYPE_IPV6:
			rte_atomic64_inc(&ctx->stats.ipv6_packets);
			rte_atomic64_add(&ctx->stats.total_bytes,
					rte_pktmbuf_pkt_len(pkts[i]));
			break;
		default:
			rte_atomic64_inc(&ctx->stats.non_ip_packets);
			rte_atomic64_add(&ctx->stats.total_bytes,
					rte_pktmbuf_pkt_len(pkts[i]));
			break;
		}
	}
}

/* Get current statistics */
void
processor_get_stats(struct processor_context *ctx, struct processor_stats *stats)
{
	stats->total_packets = ctx->stats.total_packets;
	stats->total_bytes = ctx->stats.total_bytes;
	stats->tcp_packets = ctx->stats.tcp_packets;
	stats->udp_packets = ctx->stats.udp_packets;
	stats->icmp_packets = ctx->stats.icmp_packets;
	stats->other_packets = ctx->stats.other_packets;
	stats->ipv4_packets = ctx->stats.ipv4_packets;
	stats->ipv6_packets = ctx->stats.ipv6_packets;
	stats->non_ip_packets = ctx->stats.non_ip_packets;
}

/* Reset statistics */
void
processor_reset_stats(struct processor_context *ctx)
{
	rte_atomic64_set(&ctx->stats.total_packets, 0);
	rte_atomic64_set(&ctx->stats.total_bytes, 0);
	rte_atomic64_set(&ctx->stats.tcp_packets, 0);
	rte_atomic64_set(&ctx->stats.udp_packets, 0);
	rte_atomic64_set(&ctx->stats.icmp_packets, 0);
	rte_atomic64_set(&ctx->stats.other_packets, 0);
	rte_atomic64_set(&ctx->stats.ipv4_packets, 0);
	rte_atomic64_set(&ctx->stats.ipv6_packets, 0);
	rte_atomic64_set(&ctx->stats.non_ip_packets, 0);
}

/* Cleanup processor */
void
processor_cleanup(struct processor_context *ctx)
{
	if (ctx) {
		if (ctx->flow_tracker)
			flow_tracker_cleanup(ctx->flow_tracker);
		rte_free(ctx);
	}
	printf("Processor cleaned up\n");
}
