#!/bin/bash
#
# NetWatch Run Script
# Starts all components: eBPF manager, DPDK processor, and dashboard
#

set -e

# Configuration
INTERFACE=${INTERFACE:-"lo"}  # Default to loopback for testing
EBPF_PORT=8080
DPDK_PORT=8081
DASHBOARD_PORT=5000

# Directories
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(dirname "$SCRIPT_DIR")"
EBPF_DIR="$PROJECT_DIR/src/ebpf"
DPDK_DIR="$PROJECT_DIR/src/dpdk"
DASHBOARD_DIR="$PROJECT_DIR/dashboard"

# PID file
PID_FILE="/tmp/netwatch.pids"

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

# Cleanup function
cleanup() {
    echo ""
    echo -e "${YELLOW}Shutting down NetWatch...${NC}"

    if [ -f "$PID_FILE" ]; then
        while read -r pid name; do
            if [ -n "$pid" ] && kill -0 "$pid" 2>/dev/null; then
                echo "Stopping $name (PID: $pid)"
                kill "$pid" 2>/dev/null || true
            fi
        done < "$PID_FILE"
        rm -f "$PID_FILE"
    fi

    echo -e "${GREEN}Cleanup complete${NC}"
    exit 0
}

# Set trap for cleanup
trap cleanup SIGINT SIGTERM EXIT

# Check if running as root (required for eBPF and DPDK)
if [ "$EUID" -ne 0 ]; then
    echo -e "${RED}Error: This script must be run as root${NC}"
    echo "Please run: sudo $0"
    exit 1
fi

echo "========================================"
echo "NetWatch - Network Monitor"
echo "========================================"
echo ""
echo "Interface: $INTERFACE"
echo "eBPF Manager API: http://localhost:$EBPF_PORT"
echo "DPDK Processor API: http://localhost:$DPDK_PORT"
echo "Dashboard: http://localhost:$DASHBOARD_PORT"
echo ""

# Check if binaries exist
echo "Checking binaries..."

if [ ! -f "$EBPF_DIR/bpf/xdp_filter.o" ]; then
    echo -e "${RED}Error: eBPF object not found${NC}"
    echo "Build it with: cd $EBPF_DIR/bpf && make"
    exit 1
fi

if [ ! -f "$EBPF_DIR/netwatch-ebpf" ]; then
    echo -e "${YELLOW}Building Go eBPF manager...${NC}"
    cd "$EBPF_DIR"
    go build -o netwatch-ebpf . || {
        echo -e "${RED}Failed to build eBPF manager${NC}"
        exit 1
    }
fi

if [ ! -f "$DPDK_DIR/build/netwatch-dpdk" ]; then
    echo -e "${YELLOW}Building DPDK processor...${NC}"
    cd "$DPDK_DIR"
    make || {
        echo -e "${RED}Failed to build DPDK processor${NC}"
        exit 1
    }
fi

echo -e "${GREEN}All binaries ready${NC}"
echo ""

# Clear PID file
> "$PID_FILE"

# Start eBPF Manager
echo -e "${GREEN}Starting eBPF Manager...${NC}"
cd "$EBPF_DIR"
./netwatch-ebpf -iface "$INTERFACE" -port "$EBPF_PORT" > /tmp/netwatch-ebpf.log 2>&1 &
EBPF_PID=$!
echo "$EBPF_PID ebpf-manager" >> "$PID_FILE"
echo "eBPF Manager started (PID: $EBPF_PID)"
sleep 2

# Check if eBPF manager is still running
if ! kill -0 "$EBPF_PID" 2>/dev/null; then
    echo -e "${RED}Error: eBPF Manager failed to start${NC}"
    echo "Check logs: tail /tmp/netwatch-ebpf.log"
    exit 1
fi

# Start DPDK Processor
echo -e "${GREEN}Starting DPDK Processor...${NC}"
cd "$DPDK_DIR"

# Check if hugepages are configured
HUGEPAGES=$(cat /proc/meminfo | grep HugePages_Total | awk '{print $2}')
if [ "$HUGEPAGES" -eq 0 ]; then
    echo -e "${YELLOW}Warning: No hugepages configured${NC}"
    echo "Run setup script: sudo $SCRIPT_DIR/setup.sh"
fi

# Run DPDK with generic parameters
./build/netwatch-dpdk -l 0-1 -n 4 --no-pci > /tmp/netwatch-dpdk.log 2>&1 &
DPDK_PID=$!
echo "$DPDK_PID dpdk-processor" >> "$PID_FILE"
echo "DPDK Processor started (PID: $DPDK_PID)"
sleep 2

# Check if DPDK is still running
if ! kill -0 "$DPDK_PID" 2>/dev/null; then
    echo -e "${RED}Error: DPDK Processor failed to start${NC}"
    echo "Check logs: tail /tmp/netwatch-dpdk.log"
    exit 1
fi

# Start Dashboard
echo -e "${GREEN}Starting Dashboard...${NC}"
cd "$DASHBOARD_DIR"
python3 app.py > /tmp/netwatch-dashboard.log 2>&1 &
DASHBOARD_PID=$!
echo "$DASHBOARD_PID dashboard" >> "$PID_FILE"
echo "Dashboard started (PID: $DASHBOARD_PID)"
sleep 2

echo ""
echo "========================================"
echo -e "${GREEN}NetWatch is running!${NC}"
echo "========================================"
echo ""
echo "Access the dashboard at:"
echo -e "${GREEN}http://localhost:$DASHBOARD_PORT${NC}"
echo ""
echo "API Endpoints:"
echo "  eBPF Manager:  http://localhost:$EBPF_PORT/api/stats"
echo "  DPDK Processor: http://localhost:$DPDK_PORT/api/stats"
echo ""
echo "Logs:"
echo "  eBPF:      tail -f /tmp/netwatch-ebpf.log"
echo "  DPDK:      tail -f /tmp/netwatch-dpdk.log"
echo "  Dashboard: tail -f /tmp/netwatch-dashboard.log"
echo ""
echo "Press Ctrl+C to stop all services"
echo ""

# Wait for user interrupt
while true; do
    sleep 1

    # Check if processes are still running
    if ! kill -0 "$EBPF_PID" 2>/dev/null; then
        echo -e "${RED}Error: eBPF Manager stopped unexpectedly${NC}"
        cleanup
    fi

    if ! kill -0 "$DPDK_PID" 2>/dev/null; then
        echo -e "${RED}Error: DPDK Processor stopped unexpectedly${NC}"
        cleanup
    fi

    if ! kill -0 "$DASHBOARD_PID" 2>/dev/null; then
        echo -e "${RED}Error: Dashboard stopped unexpectedly${NC}"
        cleanup
    fi
done
