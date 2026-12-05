#include "pitiq/core/trace.h"

#include "pitiq/core/memory.h"

#include <string.h>

bool trace_init(Trace *trace, TraceSnapshotFunction snapshot, const void *structure, int32_t max_steps)
{
    trace->steps = NULL;
    trace->count = 0;
    trace->capacity = 0;
    trace->max_steps = max_steps;
    trace->truncated = false;
    trace->snapshot = snapshot;
    trace->structure = structure;
    return true;
}

void trace_clear(Trace *trace)
{
    for (int32_t i = 0; i < trace->count; i++) {
        pitiq_free(trace->steps[i].state_json);
    }
    trace->count = 0;
    trace->truncated = false;
}

void trace_destroy(Trace *trace)
{
    trace_clear(trace);
    pitiq_free(trace->steps);
    trace->steps = NULL;
    trace->capacity = 0;
}

/* Returns the basename of a path such as "src/dsa/dlist.c" -> "dlist.c". */
static const char *base_name(const char *path)
{
    const char *last = path;
    for (const char *c = path; *c != '\0'; c++) {
        if (*c == '/' || *c == '\\') {
            last = c + 1;
        }
    }
    return last;
}

void trace_step(Trace *trace, const char *source_file, int line, const char *message,
                int32_t highlight_a, int32_t highlight_b)
{
    if (trace == NULL) {
        return;
    }
    if (trace->count >= trace->max_steps) {
        trace->truncated = true;
        return;
    }
    if (trace->count == trace->capacity) {
        int32_t new_capacity = trace->capacity == 0 ? 16 : trace->capacity * 2;
        TraceStep *bigger = pitiq_realloc(trace->steps, sizeof(TraceStep) * (size_t)new_capacity);
        if (bigger == NULL) {
            trace->truncated = true;
            return;
        }
        trace->steps = bigger;
        trace->capacity = new_capacity;
    }

    TraceStep *step = &trace->steps[trace->count];
    step->source_file = base_name(source_file);
    step->line = (int32_t)line;
    strncpy(step->message, message, TRACE_MESSAGE_LENGTH - 1);
    step->message[TRACE_MESSAGE_LENGTH - 1] = '\0';
    step->highlight_a = highlight_a;
    step->highlight_b = highlight_b;
    step->state_json = NULL;

    if (trace->snapshot != NULL) {
        JsonWriter writer;
        if (json_init(&writer)) {
            trace->snapshot(trace->structure, &writer);
            if (!writer.failed) {
                step->state_json = writer.text; /* the step takes ownership */
            } else {
                json_destroy(&writer);
            }
        }
    }
    trace->count++;
}

void trace_to_json(const Trace *trace, JsonWriter *out)
{
    json_begin_object(out);
    json_key_bool(out, "truncated", trace->truncated);
    json_key(out, "steps");
    json_begin_array(out);
    for (int32_t i = 0; i < trace->count; i++) {
        const TraceStep *step = &trace->steps[i];
        json_begin_object(out);
        json_key_string(out, "file", step->source_file);
        json_key_int(out, "line", step->line);
        json_key_string(out, "message", step->message);
        json_key(out, "highlight");
        json_begin_array(out);
        if (step->highlight_a >= 0) {
            json_int(out, step->highlight_a);
        }
        if (step->highlight_b >= 0) {
            json_int(out, step->highlight_b);
        }
        json_end_array(out);
        json_key(out, "state");
        json_raw(out, step->state_json);
        json_end_object(out);
    }
    json_end_array(out);
    json_end_object(out);
}
