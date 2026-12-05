/* api.h — functions exported to JavaScript from the WebAssembly module. */
#ifndef PITIQ_API_H
#define PITIQ_API_H
#include "spike.h"
void              *api_alloc(int32_t bytes);
void               api_free(void *pointer);
const SpikeResult *api_run(const int32_t *values, int32_t count, uint32_t seed_low, uint32_t seed_high);
int32_t            api_result_size(void);
#endif
