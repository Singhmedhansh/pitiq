#include "pitiq/dsa/hash_chaining.h"

#include "pitiq/adt/driver.h"
#include "pitiq/core/memory.h"

#include <stddef.h>
#include <string.h>

/* @lab:begin hash_fnv1a */
uint32_t hash_fnv1a(const char *key)
{
    uint32_t hash = 2166136261u;             /* FNV offset basis */
    for (const char *c = key; *c != '\0'; c++) {
        hash ^= (uint32_t)(unsigned char)*c; /* mix in one byte */
        hash *= 16777619u;                   /* FNV prime */
    }
    return hash;
}
/* @lab:end */

bool chained_hash_create(ChainedHash *table, int32_t bucket_count)
{
    table->size = 0;
    table->next_id = 0;
    table->rehash_count = 0;
    table->hash = hash_fnv1a;
    counters_reset(&table->counters);
    table->trace = NULL;
    table->bucket_count = 0;
    table->buckets = NULL;
    if (bucket_count <= 0) {
        return false;                        /* "% bucket_count" needs at least one bucket */
    }
    table->buckets = pitiq_calloc((size_t)bucket_count, sizeof(ChainEntry *));
    if (table->buckets == NULL) {
        return false;
    }
    table->bucket_count = bucket_count;
    table->counters.allocations++;
    return true;
}

void chained_hash_destroy(ChainedHash *table)
{
    for (int32_t b = 0; b < table->bucket_count; b++) {
        ChainEntry *entry = table->buckets[b];
        while (entry != NULL) {
            ChainEntry *next = entry->next;
            pitiq_free(entry);
            table->counters.frees++;
            entry = next;
        }
    }
    pitiq_free(table->buckets);
    table->buckets = NULL;
    table->bucket_count = 0;
    table->size = 0;
}

static int32_t bucket_of(const ChainedHash *table, const char *key, int32_t bucket_count)
{
    return (int32_t)(table->hash(key) % (uint32_t)bucket_count);
}

/* Doubles the bucket array and moves every entry to its new bucket. */
static bool rehash(ChainedHash *table)
{
    if (table->bucket_count > INT32_MAX / 2) {
        return false;
    }
    int32_t new_count = table->bucket_count * 2;
    ChainEntry **new_buckets = pitiq_calloc((size_t)new_count, sizeof(ChainEntry *));
    if (new_buckets == NULL) {
        return false;                        /* keep using the old table */
    }
    for (int32_t b = 0; b < table->bucket_count; b++) {
        ChainEntry *entry = table->buckets[b];
        while (entry != NULL) {
            ChainEntry *next = entry->next;
            int32_t target = bucket_of(table, entry->key, new_count);
            entry->next = new_buckets[target];   /* push onto the new chain */
            new_buckets[target] = entry;
            table->counters.pointer_writes += 2;
            entry = next;
        }
    }
    pitiq_free(table->buckets);
    table->buckets = new_buckets;
    table->bucket_count = new_count;
    table->rehash_count++;
    return true;
}

/* @lab:begin chained_hash_insert */
bool chained_hash_insert(ChainedHash *table, const char *key, struct Driver *driver)
{
    if (key == NULL || strlen(key) >= HASH_KEY_LENGTH) {
        return false;                          /* keys are stored in HASH_KEY_LENGTH - 1 chars */
    }
    if (table->bucket_count == 0) {
        return false;                        /* destroyed or never created */
    }
    int32_t bucket = bucket_of(table, key, table->bucket_count);
    trace_step(table->trace, __FILE__, __LINE__, "hash(key) % bucket_count chooses the bucket", bucket, -1);
    for (ChainEntry *entry = table->buckets[bucket]; entry != NULL; entry = entry->next) {
        table->counters.probes++;
        table->counters.comparisons++;
        if (strcmp(entry->key, key) == 0) {
            entry->driver = driver;          /* key already present: update */
            return true;
        }
    }
    ChainEntry *entry = pitiq_malloc(sizeof *entry);
    if (entry == NULL) {
        return false;
    }
    table->counters.allocations++;
    entry->id = table->next_id;
    table->next_id++;
    strncpy(entry->key, key, HASH_KEY_LENGTH - 1);
    entry->key[HASH_KEY_LENGTH - 1] = '\0';
    entry->driver = driver;
    entry->next = table->buckets[bucket];    /* new entry goes to the front of the chain */
    table->buckets[bucket] = entry;
    table->counters.pointer_writes += 2;
    table->size++;
    trace_step(table->trace, __FILE__, __LINE__, "Link the new entry at the front of the chain", bucket, entry->id);

    /* Keep the load factor at most 0.75: size / buckets <= 3 / 4. */
    if (table->size * 4 > table->bucket_count * 3) {
        rehash(table);                       /* if this fails the table still works, just slower */
        trace_step(table->trace, __FILE__, __LINE__, "Load factor above 0.75: double the buckets and rehash", -1, -1);
    }
    return true;
}
/* @lab:end */

/* @lab:begin chained_hash_find */
struct Driver *chained_hash_find(ChainedHash *table, const char *key)
{
    if (key == NULL || strlen(key) >= HASH_KEY_LENGTH) {
        return NULL;                          /* keys are stored in HASH_KEY_LENGTH - 1 chars */
    }
    if (table->bucket_count == 0) {
        return NULL;
    }
    int32_t bucket = bucket_of(table, key, table->bucket_count);
    trace_step(table->trace, __FILE__, __LINE__, "Go straight to the key's bucket", bucket, -1);
    for (ChainEntry *entry = table->buckets[bucket]; entry != NULL; entry = entry->next) {
        table->counters.probes++;
        table->counters.comparisons++;
        trace_step(table->trace, __FILE__, __LINE__, "Compare with this entry in the chain", bucket, entry->id);
        if (strcmp(entry->key, key) == 0) {
            return entry->driver;
        }
    }
    return NULL;
}
/* @lab:end */

bool chained_hash_erase(ChainedHash *table, const char *key)
{
    if (key == NULL || strlen(key) >= HASH_KEY_LENGTH) {
        return false;                          /* keys are stored in HASH_KEY_LENGTH - 1 chars */
    }
    if (table->bucket_count == 0) {
        return false;
    }
    int32_t bucket = bucket_of(table, key, table->bucket_count);
    ChainEntry *previous = NULL;
    for (ChainEntry *entry = table->buckets[bucket]; entry != NULL; entry = entry->next) {
        table->counters.probes++;
        if (strcmp(entry->key, key) == 0) {
            if (previous == NULL) {
                table->buckets[bucket] = entry->next;
            } else {
                previous->next = entry->next;
            }
            pitiq_free(entry);
            table->counters.frees++;
            table->size--;
            return true;
        }
        previous = entry;
    }
    return false;
}

int32_t chained_hash_longest_chain(const ChainedHash *table)
{
    int32_t longest = 0;
    for (int32_t b = 0; b < table->bucket_count; b++) {
        int32_t length = 0;
        for (const ChainEntry *entry = table->buckets[b]; entry != NULL; entry = entry->next) {
            length++;
        }
        if (length > longest) {
            longest = length;
        }
    }
    return longest;
}

bool chained_hash_check(const ChainedHash *table)
{
    int32_t count = 0;
    for (int32_t b = 0; b < table->bucket_count; b++) {
        for (const ChainEntry *entry = table->buckets[b]; entry != NULL; entry = entry->next) {
            if (bucket_of(table, entry->key, table->bucket_count) != b) {
                return false;                /* entry in the wrong bucket */
            }
            count++;
        }
    }
    return count == table->size;
}

void chained_hash_to_json(const ChainedHash *table, JsonWriter *out)
{
    json_begin_object(out);
    json_key_string(out, "kind", "hash_chaining");
    json_key_int(out, "bucketCount", table->bucket_count);
    json_key_int(out, "size", table->size);
    json_key_int(out, "rehashes", table->rehash_count);
    json_key(out, "buckets");
    json_begin_array(out);
    for (int32_t b = 0; b < table->bucket_count; b++) {
        json_begin_array(out);
        for (const ChainEntry *entry = table->buckets[b]; entry != NULL; entry = entry->next) {
            json_begin_object(out);
            json_key_int(out, "id", entry->id);
            json_key_string(out, "key", entry->key);
            json_key_int(out, "driverId", entry->driver == NULL ? -1 : entry->driver->id);
            json_end_object(out);
        }
        json_end_array(out);
    }
    json_end_array(out);
    json_end_object(out);
}

void chained_hash_snapshot(const void *table, JsonWriter *out)
{
    chained_hash_to_json((const ChainedHash *)table, out);
}
