package main

import (
	"encoding/json"
	"fmt"
	"log"
	"net/http"
	"strconv"

	"github.com/gorilla/mux"
)

// APIServer provides HTTP API for statistics
type APIServer struct {
	port      int
	collector *StatsCollector
	router    *mux.Router
}

// NewAPIServer creates a new API server
func NewAPIServer(port int, collector *StatsCollector) *APIServer {
	api := &APIServer{
		port:      port,
		collector: collector,
		router:    mux.NewRouter(),
	}

	api.setupRoutes()
	return api
}

// setupRoutes configures API routes
func (a *APIServer) setupRoutes() {
	// Enable CORS for all routes
	a.router.Use(corsMiddleware)

	// API routes
	a.router.HandleFunc("/api/stats", a.handleStats).Methods("GET")
	a.router.HandleFunc("/api/flows", a.handleFlows).Methods("GET")
	a.router.HandleFunc("/api/health", a.handleHealth).Methods("GET")

	// Serve a simple info page
	a.router.HandleFunc("/", a.handleIndex).Methods("GET")
}

// handleStats returns current global statistics
func (a *APIServer) handleStats(w http.ResponseWriter, r *http.Request) {
	stats := a.collector.GetCurrentStats()

	w.Header().Set("Content-Type", "application/json")
	if err := json.NewEncoder(w).Encode(stats); err != nil {
		log.Printf("Error encoding stats: %v", err)
		http.Error(w, "Internal server error", http.StatusInternalServerError)
	}
}

// handleFlows returns top network flows
func (a *APIServer) handleFlows(w http.ResponseWriter, r *http.Request) {
	// Get limit from query parameter (default: 10)
	limitStr := r.URL.Query().Get("limit")
	limit := 10

	if limitStr != "" {
		if l, err := strconv.Atoi(limitStr); err == nil && l > 0 {
			limit = l
			if limit > 100 {
				limit = 100 // Cap at 100
			}
		}
	}

	flows := a.collector.GetTopFlows(limit)

	w.Header().Set("Content-Type", "application/json")
	if err := json.NewEncoder(w).Encode(flows); err != nil {
		log.Printf("Error encoding flows: %v", err)
		http.Error(w, "Internal server error", http.StatusInternalServerError)
	}
}

// handleHealth returns health status
func (a *APIServer) handleHealth(w http.ResponseWriter, r *http.Request) {
	health := map[string]string{
		"status": "healthy",
		"service": "netwatch-ebpf-manager",
	}

	w.Header().Set("Content-Type", "application/json")
	json.NewEncoder(w).Encode(health)
}

// handleIndex returns API information
func (a *APIServer) handleIndex(w http.ResponseWriter, r *http.Request) {
	info := map[string]interface{}{
		"service": "NetWatch eBPF Manager",
		"version": "1.0.0",
		"endpoints": []string{
			"/api/stats - Get global statistics",
			"/api/flows?limit=10 - Get top network flows",
			"/api/health - Health check",
		},
	}

	w.Header().Set("Content-Type", "application/json")
	json.NewEncoder(w).Encode(info)
}

// Start starts the HTTP server
func (a *APIServer) Start() error {
	addr := fmt.Sprintf(":%d", a.port)
	log.Printf("API server listening on %s", addr)
	return http.ListenAndServe(addr, a.router)
}

// corsMiddleware adds CORS headers to allow cross-origin requests
func corsMiddleware(next http.Handler) http.Handler {
	return http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		w.Header().Set("Access-Control-Allow-Origin", "*")
		w.Header().Set("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS")
		w.Header().Set("Access-Control-Allow-Headers", "Content-Type, Authorization")

		if r.Method == "OPTIONS" {
			w.WriteHeader(http.StatusOK)
			return
		}

		next.ServeHTTP(w, r)
	})
}
