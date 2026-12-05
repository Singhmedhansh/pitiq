#include "pitiq/dsa/hash_open.h"

#include "pitiq/adt/driver.h"
#include "pitiq/core/memory.h"

#include <stddef.h>
#include <string.h>

bool open_hash_create(OpenHash *table, int32_t capacity)
{
    table->size = 0;
    table->tombstones = 0;
    table->rehash_count = 0;
    table->last_probe_count = 0;
    table->hash = hash_fnv1a;
    counters_reset(&table->counters);
    table->trace = NULL;
    table->capacity = 0;
    table->slots = NULL;
    if (capacity <= 0) {
        return false;                        /* "% capacity" needs at least one slot */
    }
    table->slots = pitiq_calloc((size_t)capacity, sizeof(OpenSlot)); /* calloc: all SLOT_EMPTY */
    if (table->slots == NULL) {
        return false;
    }
    table->capacity = capacity;
    table->counters.allocations++;
    return true;
}

void open_hash_destroy(OpenHash *table)
{
    pitiq_free(table->slots);
    table->slots = NULL;
    table->capacity = 0;
    table->size = 0;
    table->tombstones = 0;
}

static int32_t home_slot(const OpenHash *table, const char *key, int32_t capacity)
{
    return (int32_t)(table->hash(key) % (uint32_t)capacity);
}

/* Rebuilds the table at `new_capacity`, dropping tombstones. */
static bool resize(OpenHash *table, int32_t new_capacity)
{
    OpenSlot *new_slots = pitiq_calloc((size_t)new_capacity, sizeof(OpenSlot));
    if (new_slots == NULL) {
        return false;
    }
    for (int32_t i = 0; i < table->capacity; i++) {
        if (table->slots[i].state == SLOT_OCCUPIED) {
            int32_t slot = home_slot(table, table->slots[i].key, new_capacity);
            while (new_slots[slot].state == SLOT_OCCUPIED) {
                slot = (slot + 1) % new_capacity;
            }
            new_slots[slot] = table->slots[i];
            table->counters.element_moves++;
        }
    }
    pitiq_free(table->slots);
    table->slots = new_slots;
    table->capacity = new_capacity;
    table->tombstones = 0;
    table->rehash_count++;
    return true;
}

/* @lab:begin open_hash_insert */
bool open_hash_insert(OpenHash *table, const char *key, struct Team *team)
{
    if (key == NULL || strlen(key) >= HASH_KEY_LENGTH) {
        return false;                          /* keys are stored in HASH_KEY_LENGTH - 1 chars */
    }
    if (table->capacity == 0) {
        return false;                        /* destroyed or never created */
    }
    /* Keep occupied + deleted slots at most half the table. If the live keys
       alone need more room, double; if the excess is only tombstones (many
       erases), rebuild at the same size, which clears them. Without that
       second case, insert/erase churn would double the table forever. */
    if ((int64_t)(table->size + table->tombstones + 1) * 2 > table->capacity) {
        bool needs_room = (int64_t)(table->size + 1) * 2 > table->capacity;
        if (needs_room && table->capacity > INT32_MAX / 2) {
            return false;
        }
        if (!resize(table, needs_room ? table->capacity * 2 : table->capacity)) {
            return false;
        }
    }
    int32_t slot = home_slot(table, key, table->capacity);
    int32_t first_tombstone = -1;
    int32_t probes = 0;
    while (table->slots[slot].state != SLOT_EMPTY) {
        probes++;
        table->counters.probes++;
        trace_step(table->trace, __FILE__, __LINE__, "Slot is not empty: inspect it", slot, -1);
        if (table->slots[slot].state == SLOT_OCCUPIED && strcmp(table->slots[slot].key, key) == 0) {
            table->slots[slot].team = team;  /* key exists: update */
            table->last_probe_count = probes;
            return true;
        }
        if (table->slots[slot].state == SLOT_DELETED && first_tombstone == -1) {
            first_tombstone = slot;          /* remember a reusable slot */
        }
        slot = (slot + 1) % table->capacity; /* linear probing: try the next slot */
    }
    if (first_tombstone != -1) {
        slot = first_tombstone;              /* reuse the tombstone */
        table->tombstones--;
    }
    table->slots[slot].state = SLOT_OCCUPIED;
    strncpy(table->slots[slot].key, key, HASH_KEY_LENGTH - 1);
    table->slots[slot].key[HASH_KEY_LENGTH - 1] = '\0';
    table->slots[slot].team = team;
    table->counters.element_moves++;
    table->size++;
    table->last_probe_count = probes + 1;
    trace_step(table->trace, __FILE__, __LINE__, "Store the key in this slot", slot, -1);
    return true;
}
/* @lab:end */

/* @lab:begin open_hash_find */
struct Team *open_hash_find(OpenHash *table, const char *key)
{
    if (key == NULL || strlen(key) >= HASH_KEY_LENGTH) {
        return NULL;                          /* keys are stored in HASH_KEY_LENGTH - 1 chars */
    }
    if (table->capacity == 0) {
        return NULL;
    }
    int32_t slot = home_slot(table, key, table->capacity);
    int32_t probes = 0;
    while (table->slots[slot].state != SLOT_EMPTY && probes < table->capacity) {
        probes++;
        table->counters.probes++;
        trace_step(table->trace, __FILE__, __LINE__, "Probe this slot", slot, -1);
        if (table->slots[slot].state == SLOT_OCCUPIED) {
            table->counters.comparisons++;
            if (strcmp(table->slots[slot].key, key) == 0) {
                table->last_probe_count = probes;
                return table->slots[slot].team;
            }
        }
        slot = (slot + 1) % table->capacity; /* tombstones are skipped, not stopped at */
    }
    table->last_probe_count = probes;
    return NULL;                             /* hit an empty slot: key absent */
}
/* @lab:end */

bool open_hash_erase(OpenHash *table, const char *key)
{
    if (key == NULL || strlen(key) >= HASH_KEY_LENGTH) {
        return false;                          /* keys are stored in HASH_KEY_LENGTH - 1 chars */
    }
    if (table->capacity == 0) {
        return false;
    }
    int32_t slot = home_slot(table, key, table->capacity);
    int32_t probes = 0;
    while (table->slots[slot].state != SLOT_EMPTY && probes < table->capacity) {
        probes++;
        table->counters.probes++;
        if (table->slots[slot].state == SLOT_OCCUPIED && strcmp(table->slots[slot].key, key) == 0) {
            table->slots[slot].state = SLOT_DELETED;   /* leave a tombstone */
            table->slots[slot].team = NULL;
            table->size--;
            table->tombstones++;
            trace_step(table->trace, __FILE__, __LINE__, "Mark the slot DELETED (tombstone)", slot, -1);
            return true;
        }
        slot = (slot + 1) % table->capacity;
    }
    return false;
}

bool open_hash_check(const OpenHash *table)
{
    int32_t occupied = 0;
    int32_t deleted = 0;
    for (int32_t i = 0; i < table->capacity; i++) {
        if (table->slots[i].state == SLOT_OCCUPIED) {
            occupied++;
            /* Every slot between the home slot and here must be non-empty. */
            int32_t slot = home_slot(table, table->slots[i].key, table->capacity);
            while (slot != i) {
                if (table->slots[slot].state == SLOT_EMPTY) {
                    return false;
                }
                slot = (slot + 1) % table->capacity;
            }
        } else if (table->slots[i].state == SLOT_DELETED) {
            deleted++;
        }
    }
    return occupied == table->size && deleted == table->tombstones;
}

void open_hash_to_json(const OpenHash *table, JsonWriter *out)
{
    json_begin_object(out);
    json_key_string(out, "kind", "hash_open");
    json_key_int(out, "capacity", table->capacity);
    json_key_int(out, "size", table->size);
    json_key_int(out, "tombstones", table->tombstones);
    json_key_int(out, "rehashes", table->rehash_count);
    json_key(out, "slots");
    json_begin_array(out);
    for (int32_t i = 0; i < table->capacity; i++) {
        const OpenSlot *slot = &table->slots[i];
        json_begin_object(out);
        json_key_string(out, "state", slot->state == SLOT_EMPTY ? "empty" : slot->state == SLOT_OCCUPIED ? "occupied" : "deleted");
        if (slot->state == SLOT_OCCUPIED) {
            json_key_string(out, "key", slot->key);
            json_key_int(out, "home", home_slot(table, slot->key, table->capacity));
        }
        json_end_object(out);
    }
    json_end_array(out);
    json_end_object(out);
}

void open_hash_snapshot(const void *table, JsonWriter *out)
{
    open_hash_to_json((const OpenHash *)table, out);
}
