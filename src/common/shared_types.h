#ifndef SHARED_TYPES_H
#define SHARED_TYPES_H

#include <linux/types.h>

/* Shared data structures between eBPF and userspace */

/* Packet statistics per protocol */
struct packet_stats {
    __u64 rx_packets;
    __u64 rx_bytes;
    __u64 dropped;
};

/* Per-protocol statistics */
struct proto_stats {
    __u64 tcp_packets;
    __u64 udp_packets;
    __u64 icmp_packets;
    __u64 other_packets;
    __u64 total_bytes;
};

/* Flow key for tracking connections */
struct flow_key {
    __u32 src_ip;
    __u32 dst_ip;
    __u16 src_port;
    __u16 dst_port;
    __u8 protocol;
} __attribute__((packed));

/* Flow statistics */
struct flow_stats {
    __u64 packets;
    __u64 bytes;
    __u64 last_seen;
};

/* Global statistics structure */
struct global_stats {
    __u64 total_packets;
    __u64 total_bytes;
    __u64 tcp_packets;
    __u64 udp_packets;
    __u64 icmp_packets;
    __u64 other_packets;
    __u64 dropped_packets;
};

#endif /* __XDP_FILTER_H__ */
