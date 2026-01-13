# NetWatch Architecture

This document provides a detailed explanation of how NetWatch's components work together.

## System Overview

NetWatch is a three-tier network monitoring system that demonstrates the integration of kernel-space packet filtering (eBPF/XDP), userspace high-performance processing (DPDK), and web-based visualization (Python/JavaScript).

## Component Details

### 1. eBPF XDP Filter (Kernel Space - C)

**Location:** `src/ebpf/bpf/xdp_filter.c`

**Role:** First line of packet processing in the kernel's XDP layer

**Key Functions:**
- Attaches to network interface via XDP hook
- Runs before the kernel's network stack
- Filters and classifies packets at line rate
- Updates eBPF maps with statistics
- Can drop unwanted packets early (DDoS mitigation, etc.)

**eBPF Maps Used:**
- `stats_map`: Global statistics (per-CPU array)
- `proto_stats_map`: Per-protocol statistics
- `flow_map`: Flow tracking (LRU hash map)

**Advantages:**
- Runs in kernel space - extremely fast
- No context switches to userspace
- Can drop packets before they consume resources
- Programmable without kernel recompilation

**Limitations:**
- Limited to 4096 instructions (eBPF verifier)
- Cannot use unbounded loops
- Limited access to kernel functions
- Must pass verifier safety checks

### 2. Go eBPF Manager (Userspace - Go)

**Location:** `src/ebpf/`

**Role:** Manages the eBPF program lifecycle and exposes statistics

**Components:**

#### Loader (`loader.go`)
- Loads compiled eBPF object file
- Attaches XDP program to network interface
- Manages program lifecycle (load, attach, detach)
- Uses `cilium/ebpf` library for eBPF operations

#### Statistics Collector (`stats.go`)
- Periodically reads data from eBPF maps
- Aggregates statistics from per-CPU maps
- Maintains current state in memory
- Converts flow keys to human-readable format

#### HTTP API Server (`api.go`)
- Exposes REST API for statistics
- Endpoints:
  - `/api/stats` - Global statistics
  - `/api/flows` - Top network flows
  - `/api/health` - Service health check
- CORS-enabled for web dashboard access

**Why Go?**
- Excellent eBPF support via cilium/ebpf library
- Easy HTTP API development
- Good concurrency primitives
- Memory safety without garbage collection pauses

### 3. DPDK Packet Processor (Userspace - C)

**Location:** `src/dpdk/`

**Role:** High-performance deep packet inspection and analysis

**Components:**

#### Main Loop (`main.c`)
- Initializes DPDK Environment Abstraction Layer (EAL)
- Sets up memory pools (mbufs) for packet buffers
- Configures network ports
- Runs packet processing loop on dedicated CPU cores
- Handles graceful shutdown

#### Packet Processor (`packet_processor.c`)
- Receives packets in bursts (batch processing)
- Parses Ethernet, IP, TCP/UDP headers
- Extracts flow information
- Updates atomic statistics counters
- Passes packets to flow tracker

#### Flow Tracker (`flow_tracker.c`)
- Maintains hash table of active flows
- Tracks packets/bytes per flow
- Updates last-seen timestamps
- Supports iteration for top-N queries

#### API Server (`api_server.c`)
- Simple HTTP server using raw sockets
- Runs in separate thread
- Provides JSON responses
- Endpoints for stats and flows

**Why DPDK?**
- Bypasses kernel network stack entirely
- Poll-mode drivers (PMDs) - no interrupts
- Huge pages for memory efficiency
- Zero-copy packet processing
- Can achieve 10+ Gbps on commodity hardware

**DPDK Concepts Used:**
- **mbufs**: Packet buffer management
- **Memory pools**: Pre-allocated packet buffers
- **RSS**: Receive-side scaling across cores
- **Huge pages**: 2MB pages reduce TLB misses

### 4. Python Dashboard (Userspace - Python/JavaScript)

**Location:** `dashboard/`

**Role:** Web-based visualization and monitoring interface

**Components:**

#### Flask Backend (`app.py`)
- Lightweight web server
- Aggregates data from both eBPF and DPDK APIs
- Provides combined statistics endpoint
- Serves static HTML/CSS/JS

#### Frontend (`templates/index.html`, `static/`)
- Single-page application
- Real-time updates via polling (2-second interval)
- Chart.js for protocol distribution visualization
- Responsive design

**Data Flow:**
1. JavaScript polls `/api/combined-stats` every 2 seconds
2. Flask fetches from both eBPF (port 8080) and DPDK (port 8081)
3. Data is aggregated and returned to frontend
4. Charts and tables are updated dynamically

## Data Flow

### Packet Reception Path

```
Packet arrives on NIC
        ↓
XDP Hook (eBPF Program)
        ├─→ Update eBPF maps
        ├─→ Drop if filtered
        └─→ XDP_PASS
        ↓
Kernel Network Stack (optional)
        ↓
DPDK PMD (poll-mode)
        ↓
DPDK Packet Processor
        ├─→ Deep inspection
        └─→ Flow tracking
        ↓
Update statistics
```

### Statistics Path

```
eBPF Maps ←─────┐
     ↓          │
Go Manager      │
     ↓          │
HTTP API        │
(port 8080)     │
     ↓          │
     ├──────────┤
     ↓          │
Python          │
Dashboard       │
     ↑          │
HTTP API        │
(port 8081)     │
     ↓          │
DPDK API ───────┘
     ↑
DPDK Processor
```

## Performance Characteristics

### eBPF/XDP
- **Throughput**: 10+ Mpps (millions of packets per second)
- **Latency**: Sub-microsecond per packet
- **CPU**: Minimal overhead, runs on any core handling packet
- **Memory**: Fixed eBPF map sizes, no dynamic allocation

### DPDK
- **Throughput**: 10+ Gbps on commodity hardware
- **Latency**: 10-20 microseconds per packet
- **CPU**: Dedicated cores, 100% utilization (polling)
- **Memory**: Huge pages required (512 x 2MB = 1GB typical)

### Dashboard
- **Update Rate**: 2-second polling interval
- **Latency**: ~10-50ms API response time
- **CPU**: Minimal, I/O bound
- **Concurrent Users**: 100+ (Flask development server)

## Communication Protocols

### eBPF ↔ Go Manager
- **Method**: BPF syscalls (`bpf_map_lookup_elem`, etc.)
- **Library**: cilium/ebpf (Go)
- **Data Format**: Binary structures (C structs)

### Go Manager → Dashboard
- **Method**: HTTP REST API
- **Format**: JSON
- **Port**: 8080

### DPDK → Dashboard
- **Method**: HTTP REST API (custom server)
- **Format**: JSON
- **Port**: 8081

### Dashboard → Browser
- **Method**: HTTP
- **Format**: HTML/CSS/JavaScript
- **Port**: 5000

## Scalability

### Horizontal Scaling

**eBPF:**
- Can attach to multiple interfaces
- One XDP program per interface
- Per-CPU maps for lock-free statistics

**DPDK:**
- Can use multiple cores (configure with `-l` flag)
- RSS distributes packets across cores
- Each core processes independently

**Dashboard:**
- Can be replicated behind load balancer
- Stateless design
- Read-only access to backend APIs

### Vertical Scaling

**eBPF:**
- Limited by single-core CPU speed
- Benefits from faster CPUs
- Map sizes can be increased (with limits)

**DPDK:**
- Scales linearly with CPU cores
- More hugepages = more packet buffers
- Faster NICs supported (100G, 200G)

## Security Considerations

### eBPF
- ✅ Verifier ensures safety (no crashes)
- ✅ Cannot access arbitrary kernel memory
- ✅ Limited instruction count prevents hangs
- ⚠️ Requires root to load programs

### DPDK
- ⚠️ Runs with elevated privileges
- ⚠️ Direct hardware access
- ⚠️ Bypasses kernel security
- ✅ Isolated from kernel network stack

### Dashboard
- ⚠️ No authentication by default
- ⚠️ CORS enabled for all origins
- ✅ Read-only access (no control plane)
- 💡 Add authentication for production use

## Future Enhancements

### Performance
- AF_XDP integration (eBPF → DPDK zero-copy)
- Native XDP mode for supported drivers
- DPDK multi-queue support
- Flow cache with LRU eviction

### Features
- IPv6 support in all components
- GeoIP lookup for flows
- Packet capture (PCAP export)
- Alerting and anomaly detection
- Historical data storage (TimescaleDB)

### Deployment
- Docker containers
- Kubernetes operators
- Ansible playbooks
- Prometheus metrics exporter

## Debugging Tips

### eBPF
```bash
# View loaded programs
bpftool prog list

# Dump eBPF map
bpftool map dump id <map_id>

# Check XDP attachment
ip link show dev eth0
```

### DPDK
```bash
# Check hugepages
cat /proc/meminfo | grep Huge

# View DPDK logs
tail -f /tmp/netwatch-dpdk.log

# List DPDK-bound devices
dpdk-devbind.py --status
```

### API Testing
```bash
# Test eBPF API
curl http://localhost:8080/api/stats | jq

# Test DPDK API
curl http://localhost:8081/api/stats | jq

# Test dashboard
curl http://localhost:5000/api/combined-stats | jq
```

## References

- [XDP Tutorial](https://github.com/xdp-project/xdp-tutorial)
- [DPDK Programmer's Guide](https://doc.dpdk.org/guides/prog_guide/)
- [Cilium eBPF Go Library](https://github.com/cilium/ebpf)
- [Flask Documentation](https://flask.palletsprojects.com/)
