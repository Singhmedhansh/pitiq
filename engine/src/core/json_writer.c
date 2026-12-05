#include "pitiq/core/json_writer.h"

#include "pitiq/core/memory.h"

#include <string.h>

bool json_init(JsonWriter *writer)
{
    writer->capacity = 256;
    writer->text = pitiq_malloc(writer->capacity);
    writer->length = 0;
    writer->depth = 0;
    writer->failed = (writer->text == NULL);
    writer->needs_comma[0] = false;
    if (writer->text != NULL) {
        writer->text[0] = '\0';
    }
    return !writer->failed;
}

void json_destroy(JsonWriter *writer)
{
    pitiq_free(writer->text);
    writer->text = NULL;
    writer->length = 0;
    writer->capacity = 0;
    writer->failed = true;                   /* any later write is refused, not attempted */
}

void json_clear(JsonWriter *writer)
{
    writer->length = 0;
    writer->depth = 0;
    writer->needs_comma[0] = false;
    writer->failed = (writer->text == NULL);
    if (writer->text != NULL) {
        writer->text[0] = '\0';
    }
}

/* Appends raw characters, doubling the buffer when it is full. */
static void append(JsonWriter *writer, const char *characters, size_t count)
{
    if (writer->failed) {
        return;
    }
    if (writer->length + count + 1 > writer->capacity) {
        size_t new_capacity = writer->capacity > 0 ? writer->capacity * 2 : 256;
        while (writer->length + count + 1 > new_capacity) {
            new_capacity *= 2;
        }
        char *bigger = pitiq_realloc(writer->text, new_capacity);
        if (bigger == NULL) {
            writer->failed = true;
            return;
        }
        writer->text = bigger;
        writer->capacity = new_capacity;
    }
    memcpy(writer->text + writer->length, characters, count);
    writer->length += count;
    writer->text[writer->length] = '\0';
}

static void append_text(JsonWriter *writer, const char *characters)
{
    append(writer, characters, strlen(characters));
}

/* Writes a comma if this is not the first item at the current level. */
static void before_value(JsonWriter *writer)
{
    if (writer->needs_comma[writer->depth]) {
        append(writer, ",", 1);
    }
    writer->needs_comma[writer->depth] = true;
}

static void open_level(JsonWriter *writer, const char *bracket)
{
    before_value(writer);
    append_text(writer, bracket);
    if (writer->depth < JSON_MAX_DEPTH - 1) {
        writer->depth++;
        writer->needs_comma[writer->depth] = false;
    } else {
        writer->failed = true;
    }
}

static void close_level(JsonWriter *writer, const char *bracket)
{
    if (writer->depth > 0) {
        writer->depth--;
    }
    append_text(writer, bracket);
}

void json_begin_object(JsonWriter *writer) { open_level(writer, "{"); }
void json_end_object(JsonWriter *writer) { close_level(writer, "}"); }
void json_begin_array(JsonWriter *writer) { open_level(writer, "["); }
void json_end_array(JsonWriter *writer) { close_level(writer, "]"); }

static void write_escaped(JsonWriter *writer, const char *value)
{
    append(writer, "\"", 1);
    for (const char *c = value; *c != '\0'; c++) {
        if (*c == '"' || *c == '\\') {
            append(writer, "\\", 1);
            append(writer, c, 1);
        } else if (*c == '\n') {
            append_text(writer, "\\n");
        } else if ((unsigned char)*c < 0x20) {
            append(writer, " ", 1);
        } else {
            append(writer, c, 1);
        }
    }
    append(writer, "\"", 1);
}

void json_key(JsonWriter *writer, const char *key)
{
    before_value(writer);
    write_escaped(writer, key);
    append(writer, ":", 1);
    /* The value that follows must not add another comma. */
    writer->needs_comma[writer->depth] = false;
}

/* After a value, the next item at this level needs a comma. */
static void after_value(JsonWriter *writer)
{
    writer->needs_comma[writer->depth] = true;
}

void json_int(JsonWriter *writer, int64_t value)
{
    char digits[24];
    int count = 0;
    uint64_t magnitude = value < 0 ? (uint64_t)0 - (uint64_t)value : (uint64_t)value;
    do {
        digits[count] = (char)('0' + (int)(magnitude % 10u));
        count++;
        magnitude /= 10u;
    } while (magnitude > 0u);

    before_value(writer);
    if (value < 0) {
        append(writer, "-", 1);
    }
    while (count > 0) {
        count--;
        append(writer, &digits[count], 1);
    }
    after_value(writer);
}

void json_bool(JsonWriter *writer, bool value)
{
    before_value(writer);
    append_text(writer, value ? "true" : "false");
    after_value(writer);
}

void json_null(JsonWriter *writer)
{
    before_value(writer);
    append_text(writer, "null");
    after_value(writer);
}

void json_string(JsonWriter *writer, const char *value)
{
    before_value(writer);
    write_escaped(writer, value == NULL ? "" : value);
    after_value(writer);
}

void json_key_int(JsonWriter *writer, const char *key, int64_t value)
{
    json_key(writer, key);
    json_int(writer, value);
}

void json_key_bool(JsonWriter *writer, const char *key, bool value)
{
    json_key(writer, key);
    json_bool(writer, value);
}

void json_key_string(JsonWriter *writer, const char *key, const char *value)
{
    json_key(writer, key);
    json_string(writer, value);
}

void json_raw(JsonWriter *writer, const char *json_text)
{
    before_value(writer);
    append_text(writer, json_text == NULL ? "null" : json_text);
    after_value(writer);
}
