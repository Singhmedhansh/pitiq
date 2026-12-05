/* memory.h — counted allocation wrappers with failure injection.
 * Every engine allocation goes through these so tests can count
 * allocations and simulate malloc() returning NULL. */
#ifndef PITIQ_MEMORY_H
#define PITIQ_MEMORY_H
#include <stddef.h>

void *pitiq_malloc(size_t bytes);
void  pitiq_free(void *pointer);

long  pitiq_live_allocations(void);   /* allocations not yet freed */
long  pitiq_total_allocations(void);
void  pitiq_fail_allocation_after(long count); /* -1 disables injection */
#endif
