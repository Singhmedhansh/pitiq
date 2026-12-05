/*
 * memory.h — counted allocation functions used by every PitIQ module.
 *
 * Every malloc/calloc/realloc/free in the engine goes through these four
 * functions. They behave exactly like the C library versions, but they also
 *   - count how many blocks are currently allocated (to detect leaks), and
 *   - can pretend that memory has run out (to test error handling).
 */
#ifndef PITIQ_CORE_MEMORY_H
#define PITIQ_CORE_MEMORY_H

#include <stddef.h>
#include <stdint.h>

void *pitiq_malloc(size_t bytes);
void *pitiq_calloc(size_t count, size_t bytes_each);
void *pitiq_realloc(void *pointer, size_t new_bytes);  /* on failure the old block is kept */
void  pitiq_free(void *pointer);

int64_t pitiq_live_allocations(void);   /* blocks allocated and not yet freed */
int64_t pitiq_total_allocations(void);  /* blocks ever allocated */
int64_t pitiq_total_frees(void);

/* Test hook: the next `count` allocations succeed, then every allocation
 * fails until this is called again. Pass -1 to switch failures off. */
void pitiq_fail_allocation_after(int64_t count);

#endif
