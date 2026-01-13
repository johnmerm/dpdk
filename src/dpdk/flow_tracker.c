#include <stdio.h>
#include <string.h>
#include <rte_hash.h>
#include <rte_malloc.h>
#include <rte_cycles.h>

#include "flow_tracker.h"

/* Initialize flow tracker */
struct flow_tracker *
flow_tracker_init(uint32_t max_flows)
{
	struct flow_tracker *tracker;
	struct rte_hash_parameters hash_params = {
		.name = "flow_hash",
		.entries = max_flows,
		.key_len = sizeof(struct flow_key),
		.hash_func = rte_jhash,
		.hash_func_init_val = 0,
		.socket_id = rte_socket_id(),
	};

	tracker = rte_zmalloc("flow_tracker", sizeof(*tracker), 0);
	if (tracker == NULL) {
		printf("Failed to allocate flow tracker\n");
		return NULL;
	}

	tracker->hash = rte_hash_create(&hash_params);
	if (tracker->hash == NULL) {
		printf("Failed to create flow hash table\n");
		rte_free(tracker);
		return NULL;
	}

	tracker->stats = rte_zmalloc("flow_stats",
				     max_flows * sizeof(struct flow_stats), 0);
	if (tracker->stats == NULL) {
		printf("Failed to allocate flow stats array\n");
		rte_hash_free(tracker->hash);
		rte_free(tracker);
		return NULL;
	}

	tracker->max_flows = max_flows;

	printf("Flow tracker initialized (max flows: %u)\n", max_flows);
	return tracker;
}

/* Update flow statistics */
int
flow_tracker_update(struct flow_tracker *tracker, struct flow_key *key, uint64_t bytes)
{
	int32_t pos;
	struct flow_stats *stats;

	pos = rte_hash_lookup(tracker->hash, key);

	if (pos >= 0) {
		/* Flow exists, update stats */
		stats = &tracker->stats[pos];
		__sync_fetch_and_add(&stats->packets, 1);
		__sync_fetch_and_add(&stats->bytes, bytes);
		stats->last_seen = rte_get_timer_cycles();
	} else {
		/* New flow, add to hash table */
		pos = rte_hash_add_key(tracker->hash, key);
		if (pos < 0) {
			/* Hash table full or error */
			return -1;
		}

		stats = &tracker->stats[pos];
		stats->packets = 1;
		stats->bytes = bytes;
		stats->last_seen = rte_get_timer_cycles();
	}

	return 0;
}

/* Get flow statistics */
int
flow_tracker_get_stats(struct flow_tracker *tracker, struct flow_key *key,
		       struct flow_stats *stats)
{
	int32_t pos;

	pos = rte_hash_lookup(tracker->hash, key);
	if (pos < 0)
		return -1;

	*stats = tracker->stats[pos];
	return 0;
}

/* Get all flows */
int
flow_tracker_get_all(struct flow_tracker *tracker, struct flow_key *keys,
		     struct flow_stats *stats, uint32_t max_entries)
{
	const void *next_key;
	uint32_t iter = 0;
	int32_t pos;
	uint32_t count = 0;

	while (rte_hash_iterate(tracker->hash, (const void **)&next_key, (void **)&pos, &iter) >= 0) {
		if (count >= max_entries)
			break;

		keys[count] = *(struct flow_key *)next_key;
		stats[count] = tracker->stats[pos];
		count++;
	}

	return count;
}

/* Cleanup flow tracker */
void
flow_tracker_cleanup(struct flow_tracker *tracker)
{
	if (tracker) {
		if (tracker->hash)
			rte_hash_free(tracker->hash);
		if (tracker->stats)
			rte_free(tracker->stats);
		rte_free(tracker);
	}
	printf("Flow tracker cleaned up\n");
}
