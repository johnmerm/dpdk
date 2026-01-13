package main

import (
	"encoding/binary"
	"fmt"
	"log"
	"net"
	"sync"
	"time"
)

// GlobalStats represents global packet statistics
type GlobalStats struct {
	TotalPackets   uint64 `json:"total_packets"`
	TotalBytes     uint64 `json:"total_bytes"`
	TCPPackets     uint64 `json:"tcp_packets"`
	UDPPackets     uint64 `json:"udp_packets"`
	ICMPPackets    uint64 `json:"icmp_packets"`
	OtherPackets   uint64 `json:"other_packets"`
	DroppedPackets uint64 `json:"dropped_packets"`
	Timestamp      int64  `json:"timestamp"`
}

// FlowKey represents a network flow identifier
type FlowKey struct {
	SrcIP    string `json:"src_ip"`
	DstIP    string `json:"dst_ip"`
	SrcPort  uint16 `json:"src_port"`
	DstPort  uint16 `json:"dst_port"`
	Protocol uint8  `json:"protocol"`
}

// FlowStats represents statistics for a flow
type FlowStats struct {
	Packets  uint64 `json:"packets"`
	Bytes    uint64 `json:"bytes"`
	LastSeen int64  `json:"last_seen"`
}

// StatsCollector collects statistics from eBPF maps
type StatsCollector struct {
	objs         *XDPObjects
	currentStats *GlobalStats
	topFlows     map[FlowKey]FlowStats
	mu           sync.RWMutex
}

// NewStatsCollector creates a new stats collector
func NewStatsCollector(objs *XDPObjects) (*StatsCollector, error) {
	return &StatsCollector{
		objs:         objs,
		currentStats: &GlobalStats{},
		topFlows:     make(map[FlowKey]FlowStats),
	}, nil
}

// Collect reads statistics from eBPF maps
func (s *StatsCollector) Collect() error {
	s.mu.Lock()
	defer s.mu.Unlock()

	// Read global stats
	var key uint32 = 0
	var stats GlobalStats

	if err := s.objs.StatsMap.Lookup(&key, &stats); err != nil {
		return fmt.Errorf("failed to lookup stats: %w", err)
	}

	stats.Timestamp = time.Now().Unix()
	s.currentStats = &stats

	// Read top flows
	if err := s.collectFlows(); err != nil {
		log.Printf("Warning: failed to collect flows: %v", err)
	}

	return nil
}

// collectFlows reads flow statistics from the flow map
func (s *StatsCollector) collectFlows() error {
	flows := make(map[FlowKey]FlowStats)

	// Iterate over flow map
	var key [13]byte // sizeof(struct flow_key)
	var value [24]byte // sizeof(struct flow_stats)

	iter := s.objs.FlowMap.Iterate()
	count := 0
	maxFlows := 100 // Limit to top 100 flows

	for iter.Next(&key, &value) && count < maxFlows {
		// Parse flow key
		flowKey := FlowKey{
			SrcIP:    ipToString(binary.LittleEndian.Uint32(key[0:4])),
			DstIP:    ipToString(binary.LittleEndian.Uint32(key[4:8])),
			SrcPort:  binary.LittleEndian.Uint16(key[8:10]),
			DstPort:  binary.LittleEndian.Uint16(key[10:12]),
			Protocol: key[12],
		}

		// Parse flow stats
		flowStats := FlowStats{
			Packets:  binary.LittleEndian.Uint64(value[0:8]),
			Bytes:    binary.LittleEndian.Uint64(value[8:16]),
			LastSeen: int64(binary.LittleEndian.Uint64(value[16:24])),
		}

		flows[flowKey] = flowStats
		count++
	}

	if err := iter.Err(); err != nil {
		return fmt.Errorf("failed to iterate flows: %w", err)
	}

	s.topFlows = flows
	return nil
}

// GetCurrentStats returns the current global statistics
func (s *StatsCollector) GetCurrentStats() *GlobalStats {
	s.mu.RLock()
	defer s.mu.RUnlock()

	// Return a copy
	stats := *s.currentStats
	return &stats
}

// GetTopFlows returns the top flows
func (s *StatsCollector) GetTopFlows(limit int) map[FlowKey]FlowStats {
	s.mu.RLock()
	defer s.mu.RUnlock()

	// Return a copy of flows
	flows := make(map[FlowKey]FlowStats)
	count := 0

	for k, v := range s.topFlows {
		if count >= limit {
			break
		}
		flows[k] = v
		count++
	}

	return flows
}

// ipToString converts a uint32 IP address to string
func ipToString(ip uint32) string {
	return net.IPv4(
		byte(ip),
		byte(ip>>8),
		byte(ip>>16),
		byte(ip>>24),
	).String()
}
