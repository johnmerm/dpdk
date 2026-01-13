// NetWatch Dashboard JavaScript

let ebpfProtocolChart = null;
let dpdkProtocolChart = null;

// Format large numbers with commas
function formatNumber(num) {
    if (num === undefined || num === null) return '-';
    return num.toString().replace(/\B(?=(\d{3})+(?!\d))/g, ",");
}

// Format bytes to human readable
function formatBytes(bytes) {
    if (bytes === undefined || bytes === null || bytes === 0) return '0 B';
    const k = 1024;
    const sizes = ['B', 'KB', 'MB', 'GB', 'TB'];
    const i = Math.floor(Math.log(bytes) / Math.log(k));
    return Math.round((bytes / Math.pow(k, i)) * 100) / 100 + ' ' + sizes[i];
}

// Initialize charts
function initCharts() {
    // eBPF Protocol Chart
    const ebpfCtx = document.getElementById('ebpf-protocol-chart').getContext('2d');
    ebpfProtocolChart = new Chart(ebpfCtx, {
        type: 'doughnut',
        data: {
            labels: ['TCP', 'UDP', 'ICMP', 'Other'],
            datasets: [{
                data: [0, 0, 0, 0],
                backgroundColor: [
                    '#3b82f6',
                    '#10b981',
                    '#f59e0b',
                    '#8b5cf6'
                ],
                borderWidth: 2,
                borderColor: '#fff'
            }]
        },
        options: {
            responsive: true,
            maintainAspectRatio: true,
            plugins: {
                legend: {
                    position: 'bottom'
                }
            }
        }
    });

    // DPDK Protocol Chart
    const dpdkCtx = document.getElementById('dpdk-protocol-chart').getContext('2d');
    dpdkProtocolChart = new Chart(dpdkCtx, {
        type: 'pie',
        data: {
            labels: ['IPv4', 'IPv6', 'Non-IP'],
            datasets: [{
                data: [0, 0, 0],
                backgroundColor: [
                    '#3b82f6',
                    '#10b981',
                    '#ef4444'
                ],
                borderWidth: 2,
                borderColor: '#fff'
            }]
        },
        options: {
            responsive: true,
            maintainAspectRatio: true,
            plugins: {
                legend: {
                    position: 'bottom'
                }
            }
        }
    });
}

// Update eBPF statistics
function updateEBPFStats(stats) {
    if (stats.error) {
        document.getElementById('ebpf-status').className = 'status offline';
        return;
    }

    document.getElementById('ebpf-status').className = 'status online';
    document.getElementById('ebpf-total-packets').textContent = formatNumber(stats.total_packets);
    document.getElementById('ebpf-total-bytes').textContent = formatBytes(stats.total_bytes);
    document.getElementById('ebpf-tcp-packets').textContent = formatNumber(stats.tcp_packets);
    document.getElementById('ebpf-udp-packets').textContent = formatNumber(stats.udp_packets);
    document.getElementById('ebpf-icmp-packets').textContent = formatNumber(stats.icmp_packets);

    // Update chart
    if (ebpfProtocolChart) {
        ebpfProtocolChart.data.datasets[0].data = [
            stats.tcp_packets || 0,
            stats.udp_packets || 0,
            stats.icmp_packets || 0,
            stats.other_packets || 0
        ];
        ebpfProtocolChart.update();
    }
}

// Update DPDK statistics
function updateDPDKStats(stats) {
    if (stats.error) {
        document.getElementById('dpdk-status').className = 'status offline';
        return;
    }

    document.getElementById('dpdk-status').className = 'status online';
    document.getElementById('dpdk-total-packets').textContent = formatNumber(stats.total_packets);
    document.getElementById('dpdk-total-bytes').textContent = formatBytes(stats.total_bytes);
    document.getElementById('dpdk-ipv4-packets').textContent = formatNumber(stats.ipv4_packets);
    document.getElementById('dpdk-ipv6-packets').textContent = formatNumber(stats.ipv6_packets);
    document.getElementById('dpdk-non-ip-packets').textContent = formatNumber(stats.non_ip_packets);

    // Update chart
    if (dpdkProtocolChart) {
        dpdkProtocolChart.data.datasets[0].data = [
            stats.ipv4_packets || 0,
            stats.ipv6_packets || 0,
            stats.non_ip_packets || 0
        ];
        dpdkProtocolChart.update();
    }
}

// Protocol number to name mapping
function getProtocolName(proto) {
    const protocols = {
        6: 'TCP',
        17: 'UDP',
        1: 'ICMP'
    };
    return protocols[proto] || proto;
}

// Update eBPF flows table
function updateEBPFFlows(flowsData) {
    const tbody = document.getElementById('ebpf-flows-body');

    if (!flowsData || Object.keys(flowsData).length === 0) {
        tbody.innerHTML = '<tr><td colspan="7">No flows available</td></tr>';
        return;
    }

    // Convert object to array and sort by packets
    const flowsArray = Object.entries(flowsData).map(([key, value]) => ({
        key: JSON.parse(key),
        stats: value
    })).sort((a, b) => b.stats.packets - a.stats.packets).slice(0, 10);

    if (flowsArray.length === 0) {
        tbody.innerHTML = '<tr><td colspan="7">No flows available</td></tr>';
        return;
    }

    tbody.innerHTML = flowsArray.map(flow => `
        <tr>
            <td>${flow.key.src_ip || '-'}</td>
            <td>${flow.key.dst_ip || '-'}</td>
            <td>${flow.key.src_port || '-'}</td>
            <td>${flow.key.dst_port || '-'}</td>
            <td>${getProtocolName(flow.key.protocol)}</td>
            <td>${formatNumber(flow.stats.packets)}</td>
            <td>${formatBytes(flow.stats.bytes)}</td>
        </tr>
    `).join('');
}

// Update DPDK flows table
function updateDPDKFlows(flowsData) {
    const tbody = document.getElementById('dpdk-flows-body');

    if (!flowsData || !flowsData.flows || flowsData.flows.length === 0) {
        tbody.innerHTML = '<tr><td colspan="7">No flows available</td></tr>';
        return;
    }

    tbody.innerHTML = flowsData.flows.slice(0, 10).map(flow => `
        <tr>
            <td>${flow.src_ip || '-'}</td>
            <td>${flow.dst_ip || '-'}</td>
            <td>${flow.src_port || '-'}</td>
            <td>${flow.dst_port || '-'}</td>
            <td>${getProtocolName(flow.protocol)}</td>
            <td>${formatNumber(flow.packets)}</td>
            <td>${formatBytes(flow.bytes)}</td>
        </tr>
    `).join('');
}

// Fetch and update all data
async function fetchData() {
    try {
        const response = await fetch('/api/combined-stats');
        const data = await response.json();

        // Update eBPF stats
        if (data.ebpf_stats) {
            updateEBPFStats(data.ebpf_stats);
        }

        // Update DPDK stats
        if (data.dpdk_stats) {
            updateDPDKStats(data.dpdk_stats);
        }

        // Update flows
        if (data.ebpf_flows) {
            updateEBPFFlows(data.ebpf_flows);
        }

        if (data.dpdk_flows) {
            updateDPDKFlows(data.dpdk_flows);
        }

        // Update timestamp
        const now = new Date();
        document.getElementById('last-update').textContent = now.toLocaleTimeString();
    } catch (error) {
        console.error('Error fetching data:', error);
    }
}

// Initialize dashboard
document.addEventListener('DOMContentLoaded', () => {
    console.log('NetWatch Dashboard initialized');
    initCharts();

    // Initial fetch
    fetchData();

    // Update every 2 seconds
    setInterval(fetchData, 2000);
});
