/*
 * fixed_pool.h — STATIC memory allocation demonstration.
 *
 * The pool is a fixed-size array of RaceEvent slots that is part of the
 * Race structure, so its size is decided at compile time. Free slots are
 * chained into a "free list" using an array of next-indices. Taking or
 * returning a slot is O(1) and never calls malloc, so the race loop does
 * no dynamic allocation for events.
 */
#ifndef PITIQ_CORE_FIXED_POOL_H
#define PITIQ_CORE_FIXED_POOL_H

#include "pitiq/adt/race_event.h"

#include <stdbool.h>
#include <stdint.h>

#define EVENT_POOL_CAPACITY 128

typedef struct FixedPool {
    RaceEvent slots[EVENT_POOL_CAPACITY];      /* the storage itself */
    int32_t   next_free[EVENT_POOL_CAPACITY];  /* free-list links (-1 = end) */
    bool      in_use[EVENT_POOL_CAPACITY];
    int32_t   first_free;                      /* head of the free list */
    int32_t   used;
    int32_t   peak_used;
} FixedPool;

void       fixed_pool_init(FixedPool *pool);                       /* O(capacity) */
int32_t    fixed_pool_acquire(FixedPool *pool);                    /* O(1); -1 if full */
bool       fixed_pool_release(FixedPool *pool, int32_t index);     /* O(1); false if not in use */
RaceEvent *fixed_pool_get(FixedPool *pool, int32_t index);         /* O(1) */
bool       fixed_pool_check(const FixedPool *pool);                /* integrity check, O(capacity) */

#endif
