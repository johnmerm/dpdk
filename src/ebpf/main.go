package main

import (
	"flag"
	"fmt"
	"log"
	"os"
	"os/signal"
	"syscall"
	"time"
)

var (
	iface    = flag.String("iface", "eth0", "Network interface to attach XDP program")
	apiPort  = flag.Int("port", 8080, "HTTP API port")
	bpfObj   = flag.String("bpf", "./bpf/xdp_filter.o", "Path to BPF object file")
	interval = flag.Int("interval", 5, "Statistics update interval in seconds")
)

func main() {
	flag.Parse()

	log.Printf("NetWatch eBPF Manager starting...")
	log.Printf("Interface: %s", *iface)
	log.Printf("BPF Object: %s", *bpfObj)
	log.Printf("API Port: %d", *apiPort)

	// Load and attach XDP program
	loader, err := NewXDPLoader(*iface, *bpfObj)
	if err != nil {
		log.Fatalf("Failed to load XDP program: %v", err)
	}
	defer loader.Close()

	log.Printf("XDP program loaded and attached to %s", *iface)

	// Create stats collector
	collector, err := NewStatsCollector(loader.objs)
	if err != nil {
		log.Fatalf("Failed to create stats collector: %v", err)
	}

	// Start periodic stats collection
	go func() {
		ticker := time.NewTicker(time.Duration(*interval) * time.Second)
		defer ticker.Stop()

		for range ticker.C {
			if err := collector.Collect(); err != nil {
				log.Printf("Error collecting stats: %v", err)
			}
		}
	}()

	// Start HTTP API server
	api := NewAPIServer(*apiPort, collector)
	go func() {
		log.Printf("Starting HTTP API server on port %d", *apiPort)
		if err := api.Start(); err != nil {
			log.Fatalf("API server error: %v", err)
		}
	}()

	// Wait for interrupt signal
	sigCh := make(chan os.Signal, 1)
	signal.Notify(sigCh, os.Interrupt, syscall.SIGTERM)
	<-sigCh

	fmt.Println("\nShutting down...")
	log.Println("NetWatch eBPF Manager stopped")
}
