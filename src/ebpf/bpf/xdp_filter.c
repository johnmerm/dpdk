#include <linux/bpf.h>
#include <linux/if_ether.h>
#include <linux/ip.h>
#include <linux/ipv6.h>
#include <linux/tcp.h>
#include <linux/udp.h>
#include <linux/icmp.h>
#include <linux/in.h>
#include <bpf/bpf_helpers.h>
#include <bpf/bpf_endian.h>
#include "../../common/shared_types.h"

/* BPF map for global statistics */
struct {
    __uint(type, BPF_MAP_TYPE_PERCPU_ARRAY);
    __uint(max_entries, 1);
    __type(key, __u32);
    __type(value, struct global_stats);
} stats_map SEC(".maps");

/* BPF map for per-protocol statistics */
struct {
    __uint(type, BPF_MAP_TYPE_ARRAY);
    __uint(max_entries, 256);  /* One entry per IP protocol */
    __type(key, __u32);
    __type(value, struct packet_stats);
} proto_stats_map SEC(".maps");

/* BPF map for flow tracking */
struct {
    __uint(type, BPF_MAP_TYPE_LRU_HASH);
    __uint(max_entries, 10000);
    __type(key, struct flow_key);
    __type(value, struct flow_stats);
} flow_map SEC(".maps");

/* Helper to update statistics atomically */
static __always_inline void update_stats(__u8 protocol, __u64 bytes)
{
    __u32 key = 0;
    struct global_stats *stats;

    stats = bpf_map_lookup_elem(&stats_map, &key);
    if (stats) {
        __sync_fetch_and_add(&stats->total_packets, 1);
        __sync_fetch_and_add(&stats->total_bytes, bytes);

        switch (protocol) {
            case IPPROTO_TCP:
                __sync_fetch_and_add(&stats->tcp_packets, 1);
                break;
            case IPPROTO_UDP:
                __sync_fetch_and_add(&stats->udp_packets, 1);
                break;
            case IPPROTO_ICMP:
                __sync_fetch_and_add(&stats->icmp_packets, 1);
                break;
            default:
                __sync_fetch_and_add(&stats->other_packets, 1);
                break;
        }
    }
}

/* Helper to track flows */
static __always_inline void track_flow(struct flow_key *key, __u64 bytes)
{
    struct flow_stats *flow_stats;
    struct flow_stats new_stats = {
        .packets = 1,
        .bytes = bytes,
        .last_seen = bpf_ktime_get_ns()
    };

    flow_stats = bpf_map_lookup_elem(&flow_map, key);
    if (flow_stats) {
        __sync_fetch_and_add(&flow_stats->packets, 1);
        __sync_fetch_and_add(&flow_stats->bytes, bytes);
        flow_stats->last_seen = bpf_ktime_get_ns();
    } else {
        bpf_map_update_elem(&flow_map, key, &new_stats, BPF_ANY);
    }
}

SEC("xdp")
int xdp_filter_prog(struct xdp_md *ctx)
{
    void *data_end = (void *)(long)ctx->data_end;
    void *data = (void *)(long)ctx->data;
    struct ethhdr *eth = data;
    struct iphdr *ip;
    struct flow_key fkey = {0};
    __u64 packet_size;

    /* Bounds check for Ethernet header */
    if ((void *)(eth + 1) > data_end)
        return XDP_DROP;

    /* Only process IPv4 packets */
    if (eth->h_proto != bpf_htons(ETH_P_IP))
        return XDP_PASS;

    ip = (struct iphdr *)(eth + 1);

    /* Bounds check for IP header */
    if ((void *)(ip + 1) > data_end)
        return XDP_DROP;

    /* Calculate packet size */
    packet_size = data_end - data;

    /* Extract flow information */
    fkey.src_ip = ip->saddr;
    fkey.dst_ip = ip->daddr;
    fkey.protocol = ip->protocol;

    /* Extract port information for TCP/UDP */
    if (ip->protocol == IPPROTO_TCP) {
        struct tcphdr *tcp = (struct tcphdr *)((void *)ip + (ip->ihl * 4));
        if ((void *)(tcp + 1) > data_end)
            return XDP_PASS;

        fkey.src_port = bpf_ntohs(tcp->source);
        fkey.dst_port = bpf_ntohs(tcp->dest);
    } else if (ip->protocol == IPPROTO_UDP) {
        struct udphdr *udp = (struct udphdr *)((void *)ip + (ip->ihl * 4));
        if ((void *)(udp + 1) > data_end)
            return XDP_PASS;

        fkey.src_port = bpf_ntohs(udp->source);
        fkey.dst_port = bpf_ntohs(udp->dest);
    }

    /* Update statistics */
    update_stats(ip->protocol, packet_size);

    /* Track flow */
    track_flow(&fkey, packet_size);

    /* Pass packet to userspace for further processing */
    return XDP_PASS;
}

char _license[] SEC("license") = "GPL";
