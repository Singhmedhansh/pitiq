/*
 * trace.h — records an operation step by step for the DSA Laboratory.
 *
 * A data structure that has a Trace attached calls trace_step() at each
 * important line of an operation. Each step stores the source file and line
 * (so the web page can highlight that exact line of C), a sentence saying
 * what happened, up to two node ids to highlight, and a JSON snapshot of
 * the whole structure taken at that moment. Replaying the steps lets the
 * user move forwards and backwards through a real execution.
 *
 * When no Trace is attached (the pointer is NULL) trace_step() returns
 * immediately, so normal simulation pays almost nothing.
 */
#ifndef PITIQ_CORE_TRACE_H
#define PITIQ_CORE_TRACE_H

#include "pitiq/core/json_writer.h"

#include <stdbool.h>
#include <stdint.h>

#define TRACE_MESSAGE_LENGTH 128

typedef struct TraceStep {
    const char *source_file;               /* __FILE__ at the call */
    int32_t     line;                      /* __LINE__ at the call */
    char        message[TRACE_MESSAGE_LENGTH];
    int32_t     highlight_a;               /* node id or -1 */
    int32_t     highlight_b;               /* node id or -1 */
    char       *state_json;                /* snapshot, owned by the trace */
} TraceStep;

/* Function that writes the traced structure as JSON. */
typedef void (*TraceSnapshotFunction)(const void *structure, JsonWriter *out);

typedef struct Trace {
    TraceStep *steps;           /* dynamic array, owned */
    int32_t    count;
    int32_t    capacity;
    int32_t    max_steps;       /* stop recording after this many */
    bool       truncated;
    TraceSnapshotFunction snapshot;
    const void *structure;
} Trace;

bool trace_init(Trace *trace, TraceSnapshotFunction snapshot, const void *structure, int32_t max_steps);
void trace_destroy(Trace *trace);
void trace_clear(Trace *trace);
void trace_step(Trace *trace, const char *source_file, int line, const char *message,
                int32_t highlight_a, int32_t highlight_b);
void trace_to_json(const Trace *trace, JsonWriter *out);

#endif
