/*
 * hash_chaining.h — HASH TABLE with SEPARATE CHAINING: driver lookup by code.
 *
 *   bucket 0: -> NULL
 *   bucket 1: -> [VAR] -> [LIN] -> NULL     (two codes hashed to 1: a collision)
 *   bucket 2: -> [OKA] -> NULL
 *
 * hash(code) % bucket_count picks the bucket; colliding keys share the
 * bucket's linked list. With load factor (size / buckets) kept below 0.75
 * by doubling the table (rehashing every entry), find/insert/erase are
 * O(1) on average and O(n) only if every key collides.
 *
 * Use in PitIQ: finding a Driver from his three-letter code (CLI commands,
 * UI selection, benchmark against linear search of the standings list).
 * Ownership: owns buckets and entry nodes; does NOT own the Drivers.
 */
#ifndef PITIQ_DSA_HASH_CHAINING_H
#define PITIQ_DSA_HASH_CHAINING_H

#include "pitiq/core/counters.h"
#include "pitiq/core/json_writer.h"
#include "pitiq/core/trace.h"

#include <stdbool.h>
#include <stdint.h>

#define HASH_KEY_LENGTH 8

struct Driver;

typedef uint32_t (*HashFunction)(const char *key);

typedef struct ChainEntry {
    int32_t            id;
    char               key[HASH_KEY_LENGTH];
    struct Driver     *driver;   /* not owned */
    struct ChainEntry *next;
} ChainEntry;

typedef struct ChainedHash {
    ChainEntry  **buckets;
    int32_t       bucket_count;
    int32_t       size;
    int32_t       next_id;
    int32_t       rehash_count;
    HashFunction  hash;          /* FNV-1a by default; tests can force collisions */
    OpCounters    counters;
    Trace        *trace;
} ChainedHash;

uint32_t hash_fnv1a(const char *key);
bool chained_hash_create(ChainedHash *table, int32_t bucket_count);
void chained_hash_destroy(ChainedHash *table);
bool chained_hash_insert(ChainedHash *table, const char *key, struct Driver *driver); /* replaces an existing key */
struct Driver *chained_hash_find(ChainedHash *table, const char *key);               /* NULL if absent */
bool chained_hash_erase(ChainedHash *table, const char *key);
int32_t chained_hash_longest_chain(const ChainedHash *table);
bool chained_hash_check(const ChainedHash *table);
void chained_hash_to_json(const ChainedHash *table, JsonWriter *out);
void chained_hash_snapshot(const void *table, JsonWriter *out);

#endif
