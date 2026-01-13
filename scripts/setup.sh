#!/bin/bash
#
# NetWatch Setup Script
# Installs dependencies and prepares the environment
#

set -e

echo "========================================"
echo "NetWatch Setup Script"
echo "========================================"
echo ""

# Check if running as root
if [ "$EUID" -ne 0 ]; then
    echo "This script requires root privileges for some operations."
    echo "Please run with sudo: sudo $0"
    exit 1
fi

# Detect OS
if [ -f /etc/os-release ]; then
    . /etc/os-release
    OS=$ID
else
    echo "Cannot detect OS"
    exit 1
fi

echo "Detected OS: $OS"
echo ""

# Install dependencies based on OS
case $OS in
    ubuntu|debian)
        echo "Installing dependencies for Ubuntu/Debian..."
        apt-get update
        apt-get install -y \
            build-essential \
            gcc \
            make \
            clang \
            llvm \
            libbpf-dev \
            linux-headers-$(uname -r) \
            pkg-config \
            python3 \
            python3-pip \
            golang-go \
            git \
            wget \
            libelf-dev \
            zlib1g-dev \
            libnuma-dev \
            libpcap-dev

        # Install DPDK
        if ! pkg-config --exists libdpdk; then
            echo "Installing DPDK..."
            apt-get install -y dpdk dpdk-dev meson ninja-build
        else
            echo "DPDK is already installed"
        fi
        ;;

    fedora|rhel|centos)
        echo "Installing dependencies for Fedora/RHEL/CentOS..."
        dnf install -y \
            gcc \
            make \
            clang \
            llvm \
            libbpf-devel \
            kernel-headers \
            kernel-devel \
            pkg-config \
            python3 \
            python3-pip \
            golang \
            git \
            wget \
            elfutils-libelf-devel \
            zlib-devel \
            numactl-devel \
            libpcap-devel

        # Install DPDK
        if ! pkg-config --exists libdpdk; then
            echo "Installing DPDK..."
            dnf install -y dpdk dpdk-devel meson ninja-build
        else
            echo "DPDK is already installed"
        fi
        ;;

    arch)
        echo "Installing dependencies for Arch Linux..."
        pacman -Sy --noconfirm \
            base-devel \
            clang \
            llvm \
            libbpf \
            linux-headers \
            pkg-config \
            python \
            python-pip \
            go \
            git \
            wget \
            libelf \
            zlib \
            numactl

        # Install DPDK
        if ! pkg-config --exists libdpdk; then
            echo "Installing DPDK..."
            pacman -S --noconfirm dpdk
        else
            echo "DPDK is already installed"
        fi
        ;;

    *)
        echo "Unsupported OS: $OS"
        echo "Please install dependencies manually"
        exit 1
        ;;
esac

echo ""
echo "Installing Go dependencies..."
cd "$(dirname "$0")/../src/ebpf"
go mod download || echo "Warning: Failed to download Go modules. Run 'go mod download' manually."

echo ""
echo "Installing Python dependencies..."
cd "$(dirname "$0")/../dashboard"
pip3 install -r requirements.txt

echo ""
echo "Configuring hugepages for DPDK..."
# Setup hugepages (required for DPDK)
mkdir -p /mnt/huge
if ! grep -q "hugetlbfs" /etc/fstab; then
    echo "hugetlbfs /mnt/huge hugetlbfs defaults 0 0" >> /etc/fstab
fi
mount -t hugetlbfs nodev /mnt/huge || true

# Allocate 512 x 2MB hugepages (1GB total)
echo 512 > /sys/kernel/mm/hugepages/hugepages-2048kB/nr_hugepages

# Make hugepages persistent
if [ ! -f /etc/sysctl.d/99-hugepages.conf ]; then
    echo "vm.nr_hugepages=512" > /etc/sysctl.d/99-hugepages.conf
    sysctl -p /etc/sysctl.d/99-hugepages.conf
fi

echo ""
echo "Loading kernel modules..."
# Load necessary kernel modules
modprobe uio || true
if [ -f /lib/modules/$(uname -r)/extra/dpdk/igb_uio.ko ]; then
    insmod /lib/modules/$(uname -r)/extra/dpdk/igb_uio.ko || true
fi

echo ""
echo "========================================"
echo "Setup Complete!"
echo "========================================"
echo ""
echo "Next steps:"
echo "1. Build the eBPF program:"
echo "   cd src/ebpf/bpf && make"
echo ""
echo "2. Build the Go eBPF manager:"
echo "   cd src/ebpf && go build -o netwatch-ebpf"
echo ""
echo "3. Build the DPDK application:"
echo "   cd src/dpdk && make"
echo ""
echo "4. Run the complete system:"
echo "   sudo ./scripts/run.sh"
echo ""
