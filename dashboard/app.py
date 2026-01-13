#!/usr/bin/env python3
"""
NetWatch Dashboard - Web interface for network monitoring
Aggregates data from both eBPF manager (Go) and DPDK processor (C)
"""

import time
import requests
from flask import Flask, render_template, jsonify

app = Flask(__name__)

# Configuration
EBPF_API_URL = "http://localhost:8080/api"
DPDK_API_URL = "http://localhost:8081/api"

@app.route('/')
def index():
    """Serve the main dashboard page"""
    return render_template('index.html')

@app.route('/api/combined-stats')
def get_combined_stats():
    """Aggregate stats from both eBPF and DPDK components"""
    result = {
        'ebpf_stats': {},
        'dpdk_stats': {},
        'ebpf_flows': {},
        'dpdk_flows': {},
        'timestamp': int(time.time())
    }

    # Fetch eBPF stats
    try:
        ebpf_resp = requests.get(f'{EBPF_API_URL}/stats', timeout=2)
        if ebpf_resp.status_code == 200:
            result['ebpf_stats'] = ebpf_resp.json()
    except Exception as e:
        result['ebpf_stats'] = {'error': str(e)}

    # Fetch DPDK stats
    try:
        dpdk_resp = requests.get(f'{DPDK_API_URL}/stats', timeout=2)
        if dpdk_resp.status_code == 200:
            result['dpdk_stats'] = dpdk_resp.json()
    except Exception as e:
        result['dpdk_stats'] = {'error': str(e)}

    # Fetch eBPF flows
    try:
        ebpf_flows_resp = requests.get(f'{EBPF_API_URL}/flows?limit=10', timeout=2)
        if ebpf_flows_resp.status_code == 200:
            result['ebpf_flows'] = ebpf_flows_resp.json()
    except Exception as e:
        result['ebpf_flows'] = {'error': str(e)}

    # Fetch DPDK flows
    try:
        dpdk_flows_resp = requests.get(f'{DPDK_API_URL}/flows', timeout=2)
        if dpdk_flows_resp.status_code == 200:
            result['dpdk_flows'] = dpdk_flows_resp.json()
    except Exception as e:
        result['dpdk_flows'] = {'error': str(e)}

    return jsonify(result)

@app.route('/api/health')
def health():
    """Health check endpoint"""
    return jsonify({
        'status': 'healthy',
        'service': 'netwatch-dashboard',
        'timestamp': int(time.time())
    })

if __name__ == '__main__':
    print("=" * 60)
    print("NetWatch Dashboard Starting")
    print("=" * 60)
    print(f"eBPF Manager API: {EBPF_API_URL}")
    print(f"DPDK Processor API: {DPDK_API_URL}")
    print(f"Dashboard URL: http://localhost:5000")
    print("=" * 60)
    app.run(host='0.0.0.0', port=5000, debug=True)
