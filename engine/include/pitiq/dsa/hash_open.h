/*
 * hash_open.h — HASH TABLE with OPEN ADDRESSING (linear probing): team lookup.
 *
 * Every entry lives directly in the slot array. If a key's home slot
 * (hash % capacity) is taken, try the next slot, then the next, wrapping
 * round, until an empty slot is found ("linear probing").
 *
 * Deleting cannot simply empty a slot, because a later key may have probed
 * past it. Instead the slot is marked DELETED (a "tombstone"): searches
 * skip over it, inserts may reuse it. When used + tombstone slots exceed
 * half the table, it is rebuilt at double the size.
 *
 * Use in PitIQ: finding a Team from its code. Ownership: owns the slot
 * array; does NOT own the Teams.
 */
#ifndef PITIQ_DSA_HASH_OPEN_H
#define PITIQ_DSA_HASH_OPEN_H

#include "pitiq/core/counters.h"
#include "pitiq/core/json_writer.h"
#include "pitiq/core/trace.h"
#include "pitiq/dsa/hash_chaining.h"

#include <stdbool.h>
#include <stdint.h>

struct Team;

typedef enum SlotState {
    SLOT_EMPTY = 0,
    SLOT_OCCUPIED = 1,
    SLOT_DELETED = 2
} SlotState;

typedef struct OpenSlot {
    SlotState    state;
    char         key[HASH_KEY_LENGTH];
    struct Team *team;   /* not owned */
} OpenSlot;

typedef struct OpenHash {
    OpenSlot    *slots;
    int32_t      capacity;
    int32_t      size;         /* occupied slots */
    int32_t      tombstones;   /* deleted slots */
    int32_t      rehash_count;
    int32_t      last_probe_count;
    HashFunction hash;
    OpCounters   counters;
    Trace       *trace;
} OpenHash;

bool open_hash_create(OpenHash *table, int32_t capacity);
void open_hash_destroy(OpenHash *table);
bool open_hash_insert(OpenHash *table, const char *key, struct Team *team);
struct Team *open_hash_find(OpenHash *table, const char *key);
bool open_hash_erase(OpenHash *table, const char *key);
bool open_hash_check(const OpenHash *table);
void open_hash_to_json(const OpenHash *table, JsonWriter *out);
void open_hash_snapshot(const void *table, JsonWriter *out);

#endif
