#include "pitiq/core/memory.h"

#include <stdlib.h>

static int64_t live_allocations = 0;
static int64_t total_allocations = 0;
static int64_t total_frees = 0;
static int64_t allocations_until_failure = -1; /* -1 = never fail */

/* Returns 1 if the test hook says this allocation must fail. */
static int simulated_failure(void)
{
    if (allocations_until_failure == 0) {
        return 1;
    }
    if (allocations_until_failure > 0) {
        allocations_until_failure--;
    }
    return 0;
}

void *pitiq_malloc(size_t bytes)
{
    if (simulated_failure()) {
        return NULL;
    }
    void *pointer = malloc(bytes == 0 ? 1 : bytes);
    if (pointer != NULL) {
        live_allocations++;
        total_allocations++;
    }
    return pointer;
}

void *pitiq_calloc(size_t count, size_t bytes_each)
{
    if (simulated_failure()) {
        return NULL;
    }
    void *pointer = calloc(count == 0 ? 1 : count, bytes_each == 0 ? 1 : bytes_each);
    if (pointer != NULL) {
        live_allocations++;
        total_allocations++;
    }
    return pointer;
}

void *pitiq_realloc(void *pointer, size_t new_bytes)
{
    if (pointer == NULL) {
        return pitiq_malloc(new_bytes);
    }
    if (simulated_failure()) {
        return NULL; /* caller still owns the old block */
    }
    /* A realloc keeps the block count the same: one block in, one block out. */
    return realloc(pointer, new_bytes == 0 ? 1 : new_bytes);
}

void pitiq_free(void *pointer)
{
    if (pointer == NULL) {
        return;
    }
    live_allocations--;
    total_frees++;
    free(pointer);
}

int64_t pitiq_live_allocations(void) { return live_allocations; }
int64_t pitiq_total_allocations(void) { return total_allocations; }
int64_t pitiq_total_frees(void) { return total_frees; }
void pitiq_fail_allocation_after(int64_t count) { allocations_until_failure = count; }
