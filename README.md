# NetWatch - High-Performance Network Monitor

A multi-language network monitoring system that showcases the power of **eBPF**, **DPDK**, and modern web technologies working together for high-performance packet processing and analysis.

## Overview

NetWatch is a demonstration project that combines three powerful technologies:

- **eBPF (Extended Berkeley Packet Filter)** - Kernel-space packet filtering and classification
- **DPDK (Data Plane Development Kit)** - Userspace high-speed packet processing
- **Python/JavaScript Dashboard** - Real-time visualization and monitoring

### Architecture

```
┌─────────────────┐
│  Network        │
│  Interface      │
└────────┬────────┘
         │
    ┌────▼────────────┐
    │  XDP (C)        │  ◄── Kernel-space filtering
    │  eBPF Program   │      Fast packet classification
    └────┬────────────┘
         │
         ├─────── eBPF Maps ────┐
         │                      │
    ┌────▼────┐          ┌──────▼──────┐
    │  Drop   │          │  Go eBPF    │  ◄── Manager + API
    │ Packets │          │  Manager    │      HTTP REST API
    └─────────┘          └──────┬──────┘      Stats collection
                                │
         ┌──────────────────────┴────────────┐
         │                                   │
    ┌────▼────────┐                   ┌─────▼────────┐
    │  DPDK (C)   │                   │   Python     │
    │  Processor  │  ◄── Userspace    │  Dashboard   │
    └─────┬───────┘      Fast path    └──────────────┘
          │              Deep inspect
          │              Flow tracking
    ┌─────▼───────┐
    │  REST API   │
    └─────────────┘
```

## Features

### eBPF Component (C + Go)
- XDP-based packet filtering in kernel space
- Per-protocol packet counting (TCP, UDP, ICMP)
- Flow tracking with LRU hash map
- Zero-copy packet classification
- Go-based management daemon with HTTP API

### DPDK Component (C)
- High-performance packet processing in userspace
- Deep packet inspection
- Advanced flow tracking
- Protocol analysis (IPv4, IPv6)
- Built-in HTTP API server

### Dashboard (Python + JavaScript)
- Real-time statistics visualization
- Protocol distribution charts (Chart.js)
- Top network flows display
- Aggregated metrics from both eBPF and DPDK
- Responsive web interface

## Project Structure

```
dpdk/
├── src/
│   ├── ebpf/                      # eBPF + Go Manager
│   │   ├── bpf/
│   │   │   ├── xdp_filter.c      # XDP program (C)
│   │   │   ├── Makefile
│   │   ├── main.go               # Go manager entry point
│   │   ├── loader.go             # XDP program loader
│   │   ├── stats.go              # Statistics collector
│   │   ├── api.go                # HTTP API server
│   │   ├── go.mod
│   │   └── go.sum
│   ├── dpdk/                      # DPDK Application (C)
│   │   ├── main.c
│   │   ├── packet_processor.c/h
│   │   ├── flow_tracker.c/h
│   │   ├── api_server.c/h
│   │   └── Makefile
│   └── common/
│       └── shared_types.h         # Shared data structures
├── dashboard/                     # Python Dashboard
│   ├── app.py                     # Flask application
│   ├── templates/
│   │   └── index.html
│   ├── static/
│   │   ├── js/dashboard.js
│   │   └── css/style.css
│   └── requirements.txt
├── scripts/
│   ├── setup.sh                   # Environment setup
│   ├── run.sh                     # Launch all components
│   └── load_xdp.sh               # Manual XDP loader
├── docs/
└── README.md
```

## Prerequisites

### System Requirements
- Linux kernel 5.4+ (with eBPF/XDP support)
- Root/sudo access (required for eBPF and DPDK)
- 2+ CPU cores
- 2GB+ RAM
- Network interface supporting XDP

### Software Dependencies

**Ubuntu/Debian:**
```bash
sudo apt-get install -y \
    build-essential gcc make clang llvm \
    libbpf-dev linux-headers-$(uname -r) \
    pkg-config python3 python3-pip golang-go \
    dpdk dpdk-dev libelf-dev libnuma-dev
```

**Fedora/RHEL/CentOS:**
```bash
sudo dnf install -y \
    gcc make clang llvm \
    libbpf-devel kernel-headers kernel-devel \
    pkg-config python3 python3-pip golang \
    dpdk dpdk-devel elfutils-libelf-devel numactl-devel
```

**Arch Linux:**
```bash
sudo pacman -S --noconfirm \
    base-devel clang llvm libbpf linux-headers \
    pkg-config python python-pip go dpdk
```

## Installation

### 1. Clone the Repository
```bash
git clone <repository-url>
cd dpdk
```

### 2. Run Setup Script
```bash
sudo ./scripts/setup.sh
```

This script will:
- Install system dependencies
- Configure hugepages for DPDK
- Download Go and Python dependencies
- Load kernel modules

### 3. Build Components

**Build eBPF Program:**
```bash
cd src/ebpf/bpf
make
```

**Build Go eBPF Manager:**
```bash
cd src/ebpf
go build -o netwatch-ebpf
```

**Build DPDK Application:**
```bash
cd src/dpdk
make
```

### 4. Install Python Dependencies
```bash
cd dashboard
pip3 install -r requirements.txt
```

## Usage

### Quick Start

Run all components with a single command:

```bash
sudo ./scripts/run.sh
```

Then open your browser to: **http://localhost:5000**

### Manual Startup

If you prefer to start components individually:

**Terminal 1 - eBPF Manager:**
```bash
cd src/ebpf
sudo ./netwatch-ebpf -iface eth0 -port 8080
```

**Terminal 2 - DPDK Processor:**
```bash
cd src/dpdk
sudo ./build/netwatch-dpdk -l 0-1 -n 4
```

**Terminal 3 - Dashboard:**
```bash
cd dashboard
python3 app.py
```

### Configuration

#### eBPF Manager Options
```bash
./netwatch-ebpf -h
  -iface string     Network interface (default "eth0")
  -port int         HTTP API port (default 8080)
  -bpf string       Path to BPF object (default "./bpf/xdp_filter.o")
  -interval int     Stats update interval in seconds (default 5)
```

#### DPDK Application Options
```bash
./netwatch-dpdk [EAL options]
  Common EAL options:
    -l CORELIST     Cores to run on (e.g., 0-1)
    -n CHANNELS     Number of memory channels
    --no-pci        Disable PCI (useful for testing without NICs)
```

#### Dashboard Configuration
Edit `dashboard/app.py` to change:
- `EBPF_API_URL` - eBPF manager endpoint
- `DPDK_API_URL` - DPDK processor endpoint
- Port (default: 5000)

## API Documentation

### eBPF Manager API (Port 8080)

**GET /api/stats**
```json
{
  "total_packets": 1234567,
  "total_bytes": 987654321,
  "tcp_packets": 800000,
  "udp_packets": 400000,
  "icmp_packets": 34567,
  "other_packets": 0,
  "timestamp": 1234567890
}
```

**GET /api/flows?limit=10**
```json
{
  "flow_key": {
    "packets": 1000,
    "bytes": 1500000,
    "last_seen": 1234567890
  }
}
```

**GET /api/health**
```json
{
  "status": "healthy",
  "service": "netwatch-ebpf-manager"
}
```

### DPDK Processor API (Port 8081)

**GET /api/stats**
```json
{
  "total_packets": 1234567,
  "total_bytes": 987654321,
  "tcp_packets": 800000,
  "udp_packets": 400000,
  "icmp_packets": 34567,
  "ipv4_packets": 1200000,
  "ipv6_packets": 34567,
  "non_ip_packets": 0
}
```

**GET /api/flows**
```json
{
  "flows": [
    {
      "src_ip": "192.168.1.100",
      "dst_ip": "8.8.8.8",
      "src_port": 54321,
      "dst_port": 443,
      "protocol": 6,
      "packets": 1000,
      "bytes": 1500000
    }
  ],
  "count": 10
}
```

## Testing

### Generate Test Traffic

**Using hping3:**
```bash
# Install hping3
sudo apt-get install hping3

# Generate TCP traffic
sudo hping3 -S -p 80 -i u1000 localhost

# Generate UDP traffic
sudo hping3 --udp -p 53 -i u1000 localhost

# Generate ICMP traffic
ping -f localhost
```

**Using iperf3:**
```bash
# Terminal 1 - Start server
iperf3 -s

# Terminal 2 - Generate traffic
iperf3 -c localhost -t 60
```

### Loopback Testing

For quick testing without a physical network interface, use the loopback interface:

```bash
INTERFACE=lo sudo ./scripts/run.sh
```

Then generate traffic with `ping`, `curl`, or other tools targeting localhost.

## Troubleshooting

### eBPF Issues

**Error: "Operation not permitted"**
- Solution: Run with sudo/root privileges

**Error: "Cannot find network interface"**
- Solution: Check interface name with `ip link show`

**Error: "Failed to load BPF object"**
- Solution: Ensure kernel supports XDP (kernel 4.18+)
- Check: `cat /boot/config-$(uname -r) | grep CONFIG_XDP`

### DPDK Issues

**Error: "Cannot allocate memory"**
- Solution: Configure hugepages: `sudo ./scripts/setup.sh`
- Check: `cat /proc/meminfo | grep Huge`

**Error: "No ports available"**
- Solution: Use `--no-pci` flag for testing without physical NICs
- Or bind a NIC to DPDK: `dpdk-devbind.py --bind=uio_pci_generic eth0`

**Error: "EAL initialization failed"**
- Solution: Check DPDK installation: `pkg-config --exists libdpdk && echo "OK"`

### Dashboard Issues

**Error: "Connection refused"**
- Solution: Ensure eBPF and DPDK services are running
- Check logs: `tail /tmp/netwatch-*.log`

**No data displayed:**
- Solution: Generate network traffic on the monitored interface
- Check API endpoints: `curl http://localhost:8080/api/stats`

## Performance Tuning

### CPU Pinning
Pin DPDK to specific cores for better performance:
```bash
sudo ./build/netwatch-dpdk -l 2-3 -n 4  # Use cores 2-3
```

### Hugepages
Increase hugepages for better memory performance:
```bash
sudo sysctl -w vm.nr_hugepages=1024  # 2GB
```

### XDP Mode
For better performance, use native XDP mode (requires driver support):
- Edit `src/ebpf/loader.go`
- Change `link.XDPGenericMode` to `link.XDPDriverMode`

## Learning Resources

### eBPF
- [eBPF.io](https://ebpf.io/)
- [BPF and XDP Reference Guide](https://docs.cilium.io/en/stable/bpf/)
- [Linux XDP Tutorial](https://github.com/xdp-project/xdp-tutorial)

### DPDK
- [DPDK Official Documentation](https://doc.dpdk.org/)
- [DPDK Getting Started Guide](https://doc.dpdk.org/guides/linux_gsg/)
- [DPDK Sample Applications](https://doc.dpdk.org/guides/sample_app_ug/)

### Network Programming
- [Beej's Guide to Network Programming](https://beej.us/guide/bgnet/)
- [TCP/IP Illustrated](https://en.wikipedia.org/wiki/TCP/IP_Illustrated)

## Contributing

Contributions are welcome! Areas for improvement:
- IPv6 support in XDP program
- More protocol parsers (DNS, HTTP, etc.)
- Performance benchmarking
- Additional visualization options
- Docker containerization
- Packet capture to PCAP

## License

MIT License - See LICENSE file for details

## Acknowledgments

- DPDK project team
- eBPF/BPF community
- Cilium eBPF Go library
- Chart.js for visualizations

## Authors

Built as a demonstration of multi-language network programming combining:
- C for high-performance packet processing
- Go for modern systems programming
- Python/JavaScript for web visualization

---

**Note:** This is a demonstration/learning project. For production use, additional error handling, security hardening, and testing are recommended.
