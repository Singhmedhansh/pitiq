#include "memory.h"
#include <stdlib.h>

static long live_allocations  = 0;
static long total_allocations = 0;
static long allocations_until_failure = -1;   /* -1 means never fail */

void *pitiq_malloc(size_t bytes)
{
    if (allocations_until_failure == 0) {
        return NULL;                         /* simulated out-of-memory */
    }
    if (allocations_until_failure > 0) {
        allocations_until_failure--;
    }
    void *pointer = malloc(bytes);
    if (pointer != NULL) {
        live_allocations++;
        total_allocations++;
    }
    return pointer;
}

void pitiq_free(void *pointer)
{
    if (pointer != NULL) {
        live_allocations--;
        free(pointer);
    }
}

long pitiq_live_allocations(void)  { return live_allocations; }
long pitiq_total_allocations(void) { return total_allocations; }
void pitiq_fail_allocation_after(long count) { allocations_until_failure = count; }
