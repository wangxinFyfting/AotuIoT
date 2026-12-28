#include "cfg_file/json_parser.h"

#include <errno.h>
#include <inttypes.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define AUTOIOT_JSON_MAX_DEPTH 64u

typedef struct {
    const char *text;
    uint32 length;
    uint32 position;
    uint32 depth;
    autoiot_json_arena_t *arena;
    char *error;
    uint32 error_size;
} parser_t;

typedef struct pair_node {
    autoiot_json_pair_t pair;
    struct pair_node *next;
} pair_node_t;

typedef struct value_node {
    autoiot_json_value_t *value;
    struct value_node *next;
} value_node_t;

static autoiot_json_value_t *parse_value(parser_t *parser);

void autoiot_json_arena_init(autoiot_json_arena_t *arena,
                             void *buffer,
                             uint32 capacity)
{
    if (arena == NULL) {
        return;
    }
    arena->buffer = (uint8 *)buffer;
    arena->capacity = capacity;
    arena->offset = 0u;
}

void *autoiot_json_arena_alloc(autoiot_json_arena_t *arena, uint32 size)
{
    uint32 alignment = sizeof(void *);
    uint32 aligned;
    void *result;

    if ((arena == NULL) || (arena->buffer == NULL) || (size == 0u)) {
        return NULL;
    }
    if (arena->offset > (UINT32_MAX - (alignment - 1u))) {
        return NULL;
    }
    aligned = (arena->offset + alignment - 1u) & ~(alignment - 1u);
    if ((aligned > arena->capacity) || (size > arena->capacity - aligned)) {
        return NULL;
    }
    result = arena->buffer + aligned;
    arena->offset = aligned + size;
    memset(result, 0, size);
    return result;
}

static void set_error(parser_t *parser, const char *format, ...)
{
    va_list args;
    uint32 offset;
    int32 written;

    if ((parser->error == NULL) || (parser->error_size == 0u)) {
        return;
    }
    if (parser->error[0] != '\0') {
        return;
    }
    written = snprintf(parser->error,
                       parser->error_size,
                       "JSON byte %" PRIu32 ": ",
                       parser->position);
    if ((written < 0) || ((uint32)written >= parser->error_size)) {
        return;
    }
    offset = (uint32)written;
    va_start(args, format);
    (void)vsnprintf(parser->error + offset,
                    parser->error_size - offset,
                    format,
                    args);
    va_end(args);
}

static int32 consume(parser_t *parser, char expected)
{
    if ((parser->position >= parser->length) ||
        (parser->text[parser->position] != expected)) {
        set_error(parser, "expected '%c'", expected);
        return 0;
    }
    parser->position++;
    return 1;
}

static void skip_space(parser_t *parser)
{
    while (parser->position < parser->length) {
        char c = parser->text[parser->position];
        if ((c != ' ') && (c != '\t') && (c != '\r') && (c != '\n')) {
            break;
        }
        parser->position++;
    }
}

static int32 hex_digit(char c, uint32 *value)
{
    if ((c >= '0') && (c <= '9')) {
        *value = (uint32)(c - '0');
    } else if ((c >= 'a') && (c <= 'f')) {
        *value = (uint32)(c - 'a') + 10u;
    } else if ((c >= 'A') && (c <= 'F')) {
        *value = (uint32)(c - 'A') + 10u;
    } else {
        return 0;
    }
    return 1;
}

static int32 parse_hex4(parser_t *parser, uint32 *codepoint)
{
    uint32 index;
    uint32 digit;

    if ((parser->length - parser->position) < 4u) {
        set_error(parser, "incomplete Unicode escape");
        return 0;
    }
    *codepoint = 0u;
    for (index = 0u; index < 4u; ++index) {
        if (!hex_digit(parser->text[parser->position + index], &digit)) {
            set_error(parser, "invalid Unicode escape");
            return 0;
        }
        *codepoint = (*codepoint << 4u) | digit;
    }
    parser->position += 4u;
    return 1;
}

static int32 append_utf8(char *output,
                       uint32 output_size,
                       uint32 *used,
                       uint32 codepoint)
{
    uint8 bytes[4];
    uint32 count;
    uint32 index;

    if (codepoint <= 0x7fu) {
        bytes[0] = (uint8)codepoint;
        count = 1u;
    } else if (codepoint <= 0x7ffu) {
        bytes[0] = (uint8)(0xc0u | (codepoint >> 6u));
        bytes[1] = (uint8)(0x80u | (codepoint & 0x3fu));
        count = 2u;
    } else if (codepoint <= 0xffffu) {
        bytes[0] = (uint8)(0xe0u | (codepoint >> 12u));
        bytes[1] = (uint8)(0x80u | ((codepoint >> 6u) & 0x3fu));
        bytes[2] = (uint8)(0x80u | (codepoint & 0x3fu));
        count = 3u;
    } else if (codepoint <= 0x10ffffu) {
        bytes[0] = (uint8)(0xf0u | (codepoint >> 18u));
        bytes[1] = (uint8)(0x80u | ((codepoint >> 12u) & 0x3fu));
        bytes[2] = (uint8)(0x80u | ((codepoint >> 6u) & 0x3fu));
        bytes[3] = (uint8)(0x80u | (codepoint & 0x3fu));
        count = 4u;
    } else {
        return 0;
    }
    if ((*used > output_size) || (count > output_size - *used)) {
        return 0;
    }
    for (index = 0u; index < count; ++index) {
        output[*used + index] = (char)bytes[index];
    }
    *used += count;
    return 1;
}

static const char *parse_string(parser_t *parser)
{
    uint32 remaining;
    uint32 used = 0u;
    uint32 scan;
    char *output;

    if (!consume(parser, '"')) {
        return NULL;
    }
    scan = parser->position;
    while (scan < parser->length) {
        if (parser->text[scan] == '"') {
            break;
        }
        if ((parser->text[scan] == '\\') && (scan + 1u < parser->length)) {
            scan += 2u;
        } else {
            scan++;
        }
    }
    if (scan >= parser->length) {
        set_error(parser, "unterminated string");
        return NULL;
    }
    remaining = scan - parser->position;
    output = (char *)autoiot_json_arena_alloc(parser->arena, remaining + 1u);
    if (output == NULL) {
        set_error(parser, "arena exhausted while parsing string");
        return NULL;
    }
    while (parser->position < parser->length) {
        uint8 c = (uint8)parser->text[parser->position++];
        uint32 codepoint;
        char decoded;

        if (c == '"') {
            output[used] = '\0';
            return output;
        }
        if (c < 0x20u) {
            set_error(parser, "unescaped control character in string");
            return NULL;
        }
        if (c != '\\') {
            output[used++] = (char)c;
            continue;
        }
        if (parser->position >= parser->length) {
            set_error(parser, "incomplete escape sequence");
            return NULL;
        }
        c = (uint8)parser->text[parser->position++];
        switch (c) {
        case '"': decoded = '"'; break;
        case '\\': decoded = '\\'; break;
        case '/': decoded = '/'; break;
        case 'b': decoded = '\b'; break;
        case 'f': decoded = '\f'; break;
        case 'n': decoded = '\n'; break;
        case 'r': decoded = '\r'; break;
        case 't': decoded = '\t'; break;
        case 'u': {
            uint32 low;
            if (!parse_hex4(parser, &codepoint)) {
                return NULL;
            }
            if ((codepoint >= 0xd800u) && (codepoint <= 0xdbffu)) {
                if (((parser->length - parser->position) < 6u) ||
                    (parser->text[parser->position] != '\\') ||
                    (parser->text[parser->position + 1u] != 'u')) {
                    set_error(parser, "missing low Unicode surrogate");
                    return NULL;
                }
                parser->position += 2u;
                if (!parse_hex4(parser, &low)) {
                    return NULL;
                }
                if ((low < 0xdc00u) || (low > 0xdfffu)) {
                    set_error(parser, "invalid low Unicode surrogate");
                    return NULL;
                }
                codepoint = 0x10000u + ((codepoint - 0xd800u) << 10u) +
                            (low - 0xdc00u);
            } else if ((codepoint >= 0xdc00u) && (codepoint <= 0xdfffu)) {
                set_error(parser, "unexpected low Unicode surrogate");
                return NULL;
            }
            if (!append_utf8(output, remaining, &used, codepoint)) {
                set_error(parser, "invalid Unicode codepoint");
                return NULL;
            }
            continue;
        }
        default:
            set_error(parser, "unknown escape sequence");
            return NULL;
        }
        output[used++] = decoded;
    }
    set_error(parser, "unterminated string");
    return NULL;
}

static autoiot_json_value_t *new_value(parser_t *parser,
                                       autoiot_json_type_t type)
{
    autoiot_json_value_t *value =
        (autoiot_json_value_t *)autoiot_json_arena_alloc(parser->arena,
                                                         sizeof(*value));
    if (value == NULL) {
        set_error(parser, "arena exhausted while allocating value");
        return NULL;
    }
    value->type = type;
    return value;
}

static autoiot_json_value_t *parse_number(parser_t *parser)
{
    uint32 start = parser->position;
    uint32 number_length;
    char buffer[128];
    char *end = NULL;
    autoiot_json_value_t *value;

    if (parser->text[parser->position] == '-') {
        parser->position++;
    }
    if (parser->position >= parser->length) {
        set_error(parser, "incomplete number");
        return NULL;
    }
    if (parser->text[parser->position] == '0') {
        parser->position++;
        if ((parser->position < parser->length) &&
            (parser->text[parser->position] >= '0') &&
            (parser->text[parser->position] <= '9')) {
            set_error(parser, "leading zero in number");
            return NULL;
        }
    } else if ((parser->text[parser->position] >= '1') &&
               (parser->text[parser->position] <= '9')) {
        do {
            parser->position++;
        } while ((parser->position < parser->length) &&
                 (parser->text[parser->position] >= '0') &&
                 (parser->text[parser->position] <= '9'));
    } else {
        set_error(parser, "expected digit");
        return NULL;
    }
    if ((parser->position < parser->length) &&
        (parser->text[parser->position] == '.')) {
        parser->position++;
        if ((parser->position >= parser->length) ||
            (parser->text[parser->position] < '0') ||
            (parser->text[parser->position] > '9')) {
            set_error(parser, "expected digit after decimal point");
            return NULL;
        }
        while ((parser->position < parser->length) &&
               (parser->text[parser->position] >= '0') &&
               (parser->text[parser->position] <= '9')) {
            parser->position++;
        }
    }
    if ((parser->position < parser->length) &&
        ((parser->text[parser->position] == 'e') ||
         (parser->text[parser->position] == 'E'))) {
        parser->position++;
        if ((parser->position < parser->length) &&
            ((parser->text[parser->position] == '+') ||
             (parser->text[parser->position] == '-'))) {
            parser->position++;
        }
        if ((parser->position >= parser->length) ||
            (parser->text[parser->position] < '0') ||
            (parser->text[parser->position] > '9')) {
            set_error(parser, "expected exponent digit");
            return NULL;
        }
        while ((parser->position < parser->length) &&
               (parser->text[parser->position] >= '0') &&
               (parser->text[parser->position] <= '9')) {
            parser->position++;
        }
    }
    number_length = parser->position - start;
    if (number_length >= sizeof(buffer)) {
        set_error(parser, "number is too long");
        return NULL;
    }
    memcpy(buffer, parser->text + start, number_length);
    buffer[number_length] = '\0';
    errno = 0;
    value = new_value(parser, AUTOIOT_JSON_NUMBER);
    if (value == NULL) {
        return NULL;
    }
    value->u.number = strtod(buffer, &end);
    if ((errno == ERANGE) || (end != buffer + number_length)) {
        set_error(parser, "number is outside the supported range");
        return NULL;
    }
    return value;
}

static autoiot_json_value_t *parse_array(parser_t *parser)
{
    autoiot_json_value_t *array;
    value_node_t *head = NULL;
    value_node_t *tail = NULL;
    uint32 count = 0u;
    uint32 index = 0u;

    if (!consume(parser, '[')) {
        return NULL;
    }
    array = new_value(parser, AUTOIOT_JSON_ARRAY);
    if (array == NULL) {
        return NULL;
    }
    skip_space(parser);
    if ((parser->position < parser->length) &&
        (parser->text[parser->position] == ']')) {
        parser->position++;
        return array;
    }
    for (;;) {
        value_node_t *node;
        skip_space(parser);
        node = (value_node_t *)autoiot_json_arena_alloc(parser->arena,
                                                        sizeof(*node));
        if (node == NULL) {
            set_error(parser, "arena exhausted while parsing array");
            return NULL;
        }
        node->value = parse_value(parser);
        if (node->value == NULL) {
            return NULL;
        }
        if (tail == NULL) {
            head = node;
        } else {
            tail->next = node;
        }
        tail = node;
        count++;
        skip_space(parser);
        if ((parser->position < parser->length) &&
            (parser->text[parser->position] == ']')) {
            parser->position++;
            break;
        }
        if (!consume(parser, ',')) {
            return NULL;
        }
    }
    if (count > 0u) {
        value_node_t *node = head;
        array->u.array.items = (autoiot_json_value_t **)
            autoiot_json_arena_alloc(parser->arena,
                                     count * sizeof(*array->u.array.items));
        if (array->u.array.items == NULL) {
            set_error(parser, "arena exhausted while finalizing array");
            return NULL;
        }
        while (node != NULL) {
            array->u.array.items[index++] = node->value;
            node = node->next;
        }
        array->u.array.count = count;
    }
    return array;
}

static autoiot_json_value_t *parse_object(parser_t *parser)
{
    autoiot_json_value_t *object;
    pair_node_t *head = NULL;
    pair_node_t *tail = NULL;
    uint32 count = 0u;
    uint32 index = 0u;

    if (!consume(parser, '{')) {
        return NULL;
    }
    object = new_value(parser, AUTOIOT_JSON_OBJECT);
    if (object == NULL) {
        return NULL;
    }
    skip_space(parser);
    if ((parser->position < parser->length) &&
        (parser->text[parser->position] == '}')) {
        parser->position++;
        return object;
    }
    for (;;) {
        pair_node_t *node;
        skip_space(parser);
        node = (pair_node_t *)autoiot_json_arena_alloc(parser->arena,
                                                       sizeof(*node));
        if (node == NULL) {
            set_error(parser, "arena exhausted while parsing object");
            return NULL;
        }
        node->pair.key = parse_string(parser);
        if (node->pair.key == NULL) {
            return NULL;
        }
        skip_space(parser);
        if (!consume(parser, ':')) {
            return NULL;
        }
        skip_space(parser);
        node->pair.value = parse_value(parser);
        if (node->pair.value == NULL) {
            return NULL;
        }
        if (tail == NULL) {
            head = node;
        } else {
            tail->next = node;
        }
        tail = node;
        count++;
        skip_space(parser);
        if ((parser->position < parser->length) &&
            (parser->text[parser->position] == '}')) {
            parser->position++;
            break;
        }
        if (!consume(parser, ',')) {
            return NULL;
        }
    }
    if (count > 0u) {
        pair_node_t *node = head;
        object->u.object.pairs = (autoiot_json_pair_t *)
            autoiot_json_arena_alloc(parser->arena,
                                     count * sizeof(*object->u.object.pairs));
        if (object->u.object.pairs == NULL) {
            set_error(parser, "arena exhausted while finalizing object");
            return NULL;
        }
        while (node != NULL) {
            object->u.object.pairs[index++] = node->pair;
            node = node->next;
        }
        object->u.object.count = count;
    }
    return object;
}

static autoiot_json_value_t *parse_value(parser_t *parser)
{
    autoiot_json_value_t *value = NULL;
    char c;

    if (parser->depth >= AUTOIOT_JSON_MAX_DEPTH) {
        set_error(parser, "maximum nesting depth exceeded");
        return NULL;
    }
    skip_space(parser);
    if (parser->position >= parser->length) {
        set_error(parser, "expected value");
        return NULL;
    }
    c = parser->text[parser->position];
    parser->depth++;
    if (c == '{') {
        value = parse_object(parser);
    } else if (c == '[') {
        value = parse_array(parser);
    } else if (c == '"') {
        const char *string = parse_string(parser);
        if (string != NULL) {
            value = new_value(parser, AUTOIOT_JSON_STRING);
            if (value != NULL) {
                value->u.string = string;
            }
        }
    } else if ((c == '-') || ((c >= '0') && (c <= '9'))) {
        value = parse_number(parser);
    } else if (((parser->length - parser->position) >= 4u) &&
               (memcmp(parser->text + parser->position, "true", 4u) == 0)) {
        parser->position += 4u;
        value = new_value(parser, AUTOIOT_JSON_BOOL);
        if (value != NULL) {
            value->u.boolean = 1;
        }
    } else if (((parser->length - parser->position) >= 5u) &&
               (memcmp(parser->text + parser->position, "false", 5u) == 0)) {
        parser->position += 5u;
        value = new_value(parser, AUTOIOT_JSON_BOOL);
        if (value != NULL) {
            value->u.boolean = 0;
        }
    } else if (((parser->length - parser->position) >= 4u) &&
               (memcmp(parser->text + parser->position, "null", 4u) == 0)) {
        parser->position += 4u;
        value = new_value(parser, AUTOIOT_JSON_NULL);
    } else {
        set_error(parser, "unexpected character '%c'", c);
    }
    parser->depth--;
    return value;
}

autoiot_json_value_t *autoiot_json_parse(const char *text,
                                         uint32 length,
                                         autoiot_json_arena_t *arena,
                                         char *error,
                                         uint32 error_size)
{
    parser_t parser;
    autoiot_json_value_t *root;

    if ((error != NULL) && (error_size > 0u)) {
        error[0] = '\0';
    }
    if ((text == NULL) || (arena == NULL)) {
        if ((error != NULL) && (error_size > 0u)) {
            (void)snprintf(error, error_size, "invalid parser argument");
        }
        return NULL;
    }
    memset(&parser, 0, sizeof(parser));
    parser.text = text;
    parser.length = length;
    parser.arena = arena;
    parser.error = error;
    parser.error_size = error_size;
    root = parse_value(&parser);
    if (root == NULL) {
        return NULL;
    }
    skip_space(&parser);
    if (parser.position != parser.length) {
        set_error(&parser, "trailing content after root value");
        return NULL;
    }
    return root;
}

const autoiot_json_value_t *autoiot_json_object_get(
    const autoiot_json_value_t *object,
    const char *key)
{
    uint32 index;

    if ((object == NULL) || (key == NULL) ||
        (object->type != AUTOIOT_JSON_OBJECT)) {
        return NULL;
    }
    for (index = 0u; index < object->u.object.count; ++index) {
        if (strcmp(object->u.object.pairs[index].key, key) == 0) {
            return object->u.object.pairs[index].value;
        }
    }
    return NULL;
}

const autoiot_json_value_t *autoiot_json_array_get(
    const autoiot_json_value_t *array,
    uint32 index)
{
    if ((array == NULL) || (array->type != AUTOIOT_JSON_ARRAY) ||
        (index >= array->u.array.count)) {
        return NULL;
    }
    return array->u.array.items[index];
}
