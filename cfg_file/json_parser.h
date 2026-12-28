#ifndef AUTOIOT_JSON_PARSER_H
#define AUTOIOT_JSON_PARSER_H

#include "autoiot_common.h"

typedef enum {
    AUTOIOT_JSON_NULL,
    AUTOIOT_JSON_BOOL,
    AUTOIOT_JSON_NUMBER,
    AUTOIOT_JSON_STRING,
    AUTOIOT_JSON_ARRAY,
    AUTOIOT_JSON_OBJECT
} autoiot_json_type_t;

typedef struct autoiot_json_value autoiot_json_value_t;

typedef struct {
    const char *key;
    autoiot_json_value_t *value;
} autoiot_json_pair_t;

struct autoiot_json_value {
    autoiot_json_type_t type;
    union {
        int32 boolean;
        double number;
        const char *string;
        struct {
            autoiot_json_value_t **items;
            uint32 count;
        } array;
        struct {
            autoiot_json_pair_t *pairs;
            uint32 count;
        } object;
    } u;
};

typedef struct {
    uint8 *buffer;
    uint32 capacity;
    uint32 offset;
} autoiot_json_arena_t;

void autoiot_json_arena_init(autoiot_json_arena_t *arena,
                             void *buffer,
                             uint32 capacity);
void *autoiot_json_arena_alloc(autoiot_json_arena_t *arena, uint32 size);

autoiot_json_value_t *autoiot_json_parse(const char *text,
                                         uint32 length,
                                         autoiot_json_arena_t *arena,
                                         char *error,
                                         uint32 error_size);

const autoiot_json_value_t *autoiot_json_object_get(
    const autoiot_json_value_t *object,
    const char *key);

const autoiot_json_value_t *autoiot_json_array_get(
    const autoiot_json_value_t *array,
    uint32 index);

#endif
