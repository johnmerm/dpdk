# NetWatch Top-Level Makefile

.PHONY: all build clean ebpf dpdk help setup

all: build

help:
	@echo "NetWatch - High-Performance Network Monitor"
	@echo ""
	@echo "Available targets:"
	@echo "  make build     - Build all components (eBPF, Go, DPDK)"
	@echo "  make ebpf      - Build eBPF XDP program"
	@echo "  make go        - Build Go eBPF manager"
	@echo "  make dpdk      - Build DPDK processor"
	@echo "  make clean     - Clean all build artifacts"
	@echo "  make setup     - Run setup script (requires sudo)"
	@echo "  make run       - Run all components (requires sudo)"
	@echo ""
	@echo "Components:"
	@echo "  eBPF:     src/ebpf/bpf/"
	@echo "  Go:       src/ebpf/"
	@echo "  DPDK:     src/dpdk/"
	@echo "  Dashboard: dashboard/"

build: ebpf go dpdk
	@echo ""
	@echo "==================================="
	@echo "Build complete!"
	@echo "==================================="
	@echo ""
	@echo "To run the system:"
	@echo "  sudo ./scripts/run.sh"

ebpf:
	@echo "Building eBPF XDP program..."
	@cd src/ebpf/bpf && $(MAKE)

go:
	@echo "Building Go eBPF manager..."
	@cd src/ebpf && go build -o netwatch-ebpf .

dpdk:
	@echo "Building DPDK processor..."
	@cd src/dpdk && $(MAKE)

clean:
	@echo "Cleaning build artifacts..."
	@cd src/ebpf/bpf && $(MAKE) clean || true
	@rm -f src/ebpf/netwatch-ebpf
	@cd src/dpdk && $(MAKE) clean || true
	@echo "Clean complete"

setup:
	@echo "Running setup script..."
	@sudo ./scripts/setup.sh

run:
	@echo "Starting NetWatch..."
	@sudo ./scripts/run.sh
