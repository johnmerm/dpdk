#ifndef FLOW_TRACKER_H
#define FLOW_TRACKER_H

#include <stdint.h>
#include <rte_hash.h>
#include "../common/shared_types.h"

/* Flow tracker structure */
struct flow_tracker {
	struct rte_hash *hash;
	struct flow_stats *stats;
	uint32_t max_flows;
};

/* Initialize flow tracker */
struct flow_tracker *flow_tracker_init(uint32_t max_flows);

/* Update flow statistics */
int flow_tracker_update(struct flow_tracker *tracker, struct flow_key *key, uint64_t bytes);

/* Get flow statistics */
int flow_tracker_get_stats(struct flow_tracker *tracker, struct flow_key *key, struct flow_stats *stats);

/* Get all flows */
int flow_tracker_get_all(struct flow_tracker *tracker, struct flow_key *keys, struct flow_stats *stats, uint32_t max_entries);

/* Cleanup flow tracker */
void flow_tracker_cleanup(struct flow_tracker *tracker);

#endif /* FLOW_TRACKER_H */
