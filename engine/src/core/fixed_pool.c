#include "pitiq/core/fixed_pool.h"

#include <stddef.h>

void fixed_pool_init(FixedPool *pool)
{
    /* Chain every slot into the free list: 0 -> 1 -> 2 -> ... -> -1 */
    for (int32_t i = 0; i < EVENT_POOL_CAPACITY; i++) {
        pool->next_free[i] = (i + 1 < EVENT_POOL_CAPACITY) ? i + 1 : -1;
        pool->in_use[i] = false;
    }
    pool->first_free = 0;
    pool->used = 0;
    pool->peak_used = 0;
}

int32_t fixed_pool_acquire(FixedPool *pool)
{
    int32_t index = pool->first_free;
    if (index == -1) {
        return -1;                                 /* pool exhausted */
    }
    pool->first_free = pool->next_free[index];     /* unlink from the free list */
    pool->next_free[index] = -1;
    pool->in_use[index] = true;
    pool->used++;
    if (pool->used > pool->peak_used) {
        pool->peak_used = pool->used;
    }
    return index;
}

bool fixed_pool_release(FixedPool *pool, int32_t index)
{
    if (index < 0 || index >= EVENT_POOL_CAPACITY || !pool->in_use[index]) {
        return false;                              /* double release or bad index */
    }
    pool->in_use[index] = false;
    pool->next_free[index] = pool->first_free;     /* push onto the free list */
    pool->first_free = index;
    pool->used--;
    return true;
}

RaceEvent *fixed_pool_get(FixedPool *pool, int32_t index)
{
    if (index < 0 || index >= EVENT_POOL_CAPACITY || !pool->in_use[index]) {
        return NULL;
    }
    return &pool->slots[index];
}

bool fixed_pool_check(const FixedPool *pool)
{
    int32_t free_count = 0;
    int32_t index = pool->first_free;
    while (index != -1) {
        if (index < 0 || index >= EVENT_POOL_CAPACITY || pool->in_use[index]) {
            return false;
        }
        free_count++;
        if (free_count > EVENT_POOL_CAPACITY) {
            return false;                          /* cycle in the free list */
        }
        index = pool->next_free[index];
    }
    return free_count + pool->used == EVENT_POOL_CAPACITY;
}
