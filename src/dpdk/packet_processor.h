#ifndef PACKET_PROCESSOR_H
#define PACKET_PROCESSOR_H

#include <rte_mbuf.h>
#include <rte_atomic.h>
#include <stdint.h>

/* Processor statistics */
struct processor_stats {
	rte_atomic64_t total_packets;
	rte_atomic64_t total_bytes;
	rte_atomic64_t tcp_packets;
	rte_atomic64_t udp_packets;
	rte_atomic64_t icmp_packets;
	rte_atomic64_t other_packets;
	rte_atomic64_t ipv4_packets;
	rte_atomic64_t ipv6_packets;
	rte_atomic64_t non_ip_packets;
};

/* Processor context */
struct processor_context {
	struct processor_stats stats;
	struct flow_tracker *flow_tracker;
	uint64_t start_time;
};

/* Initialize processor */
struct processor_context *processor_init(void);

/* Process a burst of packets */
void process_packets(struct processor_context *ctx, struct rte_mbuf **pkts, uint16_t nb_pkts);

/* Get current statistics */
void processor_get_stats(struct processor_context *ctx, struct processor_stats *stats);

/* Reset statistics */
void processor_reset_stats(struct processor_context *ctx);

/* Cleanup processor */
void processor_cleanup(struct processor_context *ctx);

#endif /* PACKET_PROCESSOR_H */
