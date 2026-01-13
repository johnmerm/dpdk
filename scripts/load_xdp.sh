#!/bin/bash
#
# Load XDP program manually (useful for testing)
#

set -e

INTERFACE=${1:-"lo"}
XDP_OBJ="$(dirname "$0")/../src/ebpf/bpf/xdp_filter.o"

if [ ! -f "$XDP_OBJ" ]; then
    echo "Error: XDP object not found at $XDP_OBJ"
    echo "Build it first: cd src/ebpf/bpf && make"
    exit 1
fi

if [ "$EUID" -ne 0 ]; then
    echo "This script must be run as root"
    exit 1
fi

echo "Loading XDP program on interface: $INTERFACE"
ip link set dev "$INTERFACE" xdpgeneric obj "$XDP_OBJ" sec xdp

echo "XDP program loaded successfully"
echo ""
echo "To unload, run:"
echo "  sudo ip link set dev $INTERFACE xdpgeneric off"
