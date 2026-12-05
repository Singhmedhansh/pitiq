/*
 * json_writer.h — builds JSON text in a growing character buffer.
 * Used to send structure snapshots, traces and results to the web app.
 * The writer inserts commas itself, so callers only describe the shape.
 */
#ifndef PITIQ_CORE_JSON_WRITER_H
#define PITIQ_CORE_JSON_WRITER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define JSON_MAX_DEPTH 32

typedef struct JsonWriter {
    char  *text;        /* NUL-terminated output */
    size_t length;
    size_t capacity;
    bool   failed;      /* set if memory ran out; the text is then incomplete */
    int    depth;
    bool   needs_comma[JSON_MAX_DEPTH];
} JsonWriter;

bool json_init(JsonWriter *writer);
void json_destroy(JsonWriter *writer);
void json_clear(JsonWriter *writer);

void json_begin_object(JsonWriter *writer);
void json_end_object(JsonWriter *writer);
void json_begin_array(JsonWriter *writer);
void json_end_array(JsonWriter *writer);
void json_key(JsonWriter *writer, const char *key);   /* next value belongs to this key */

void json_int(JsonWriter *writer, int64_t value);
void json_bool(JsonWriter *writer, bool value);
void json_null(JsonWriter *writer);
void json_string(JsonWriter *writer, const char *value);
void json_raw(JsonWriter *writer, const char *json_text); /* inserts already-valid JSON as one value */

/* Shortcuts for "key": value pairs. */
void json_key_int(JsonWriter *writer, const char *key, int64_t value);
void json_key_bool(JsonWriter *writer, const char *key, bool value);
void json_key_string(JsonWriter *writer, const char *key, const char *value);

#endif
