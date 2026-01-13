package main

import (
	"fmt"
	"log"
	"net"

	"github.com/cilium/ebpf"
	"github.com/cilium/ebpf/link"
)

// XDPObjects contains the eBPF maps and programs
type XDPObjects struct {
	StatsMap      *ebpf.Map `ebpf:"stats_map"`
	ProtoStatsMap *ebpf.Map `ebpf:"proto_stats_map"`
	FlowMap       *ebpf.Map `ebpf:"flow_map"`
	XdpFilterProg *ebpf.Program `ebpf:"xdp_filter_prog"`
}

// XDPLoader handles loading and attaching XDP programs
type XDPLoader struct {
	iface string
	link  link.Link
	objs  *XDPObjects
	spec  *ebpf.CollectionSpec
}

// NewXDPLoader creates a new XDP loader and attaches the program
func NewXDPLoader(iface, objPath string) (*XDPLoader, error) {
	// Load the eBPF object file
	spec, err := ebpf.LoadCollectionSpec(objPath)
	if err != nil {
		return nil, fmt.Errorf("failed to load BPF object: %w", err)
	}

	// Load the eBPF objects
	objs := &XDPObjects{}
	if err := spec.LoadAndAssign(objs, nil); err != nil {
		return nil, fmt.Errorf("failed to load eBPF objects: %w", err)
	}

	// Get the network interface
	netIface, err := net.InterfaceByName(iface)
	if err != nil {
		objs.Close()
		return nil, fmt.Errorf("failed to get interface %s: %w", iface, err)
	}

	// Attach XDP program to interface
	l, err := link.AttachXDP(link.XDPOptions{
		Program:   objs.XdpFilterProg,
		Interface: netIface.Index,
		Flags:     link.XDPGenericMode, // Use generic mode for compatibility
	})
	if err != nil {
		objs.Close()
		return nil, fmt.Errorf("failed to attach XDP program: %w", err)
	}

	log.Printf("XDP program attached to interface %s (index: %d)", iface, netIface.Index)

	return &XDPLoader{
		iface: iface,
		link:  l,
		objs:  objs,
		spec:  spec,
	}, nil
}

// Close detaches the XDP program and closes all resources
func (l *XDPLoader) Close() error {
	log.Printf("Detaching XDP program from %s", l.iface)

	if l.link != nil {
		if err := l.link.Close(); err != nil {
			return fmt.Errorf("failed to detach XDP program: %w", err)
		}
	}

	if l.objs != nil {
		l.objs.Close()
	}

	return nil
}

// Close closes all eBPF objects
func (o *XDPObjects) Close() {
	if o.StatsMap != nil {
		o.StatsMap.Close()
	}
	if o.ProtoStatsMap != nil {
		o.ProtoStatsMap.Close()
	}
	if o.FlowMap != nil {
		o.FlowMap.Close()
	}
	if o.XdpFilterProg != nil {
		o.XdpFilterProg.Close()
	}
}
