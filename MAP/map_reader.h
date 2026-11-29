/* SPDX-License-Identifier: Unlicense

   This code is a reference implementation, provided in the hope that it
   is useful, but it may not be perfect.

   This is free and unencumbered software released into the public
   domain.

   Anyone is free to copy, modify, publish, use, compile, sell, or
   distribute this software, either in source code form or as a compiled
   binary, for any purpose, commercial or non-commercial, and by any
   means.

   In jurisdictions that recognize copyright laws, the author or authors
   of this software dedicate any and all copyright interest in the
   software to the public domain. We make this dedication for the
   benefit of the public at large and to the detriment of our heirs and
   successors. We intend this dedication to be an overt act of
   relinquishment in perpetuity of all present and future rights to this
   software under copyright law.

   THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
   EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
   MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
   NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS BE LIABLE FOR ANY
   CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
   TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
   SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

   For more information, please refer to <https://unlicense.org/> */

/* map_reader.h: a reference reader for Quake and Half-Life `.map`
   text.

   This header reads a whole `.map` file, already in memory, into plain
   structs: entities, which hold settings and brushes, and brushes,
   which hold faces. It reads faces in both forms of texture alignment,
   the standard form and the Valve 220 form. It reads only; it has no
   writer.

   To use it, write

       #define MAP_READER_IMPLEMENTATION
       #include "map_reader.h"

   in exactly one C file. Every other file includes the header without
   the define, and gets only the declarations. Then call `map_read` with
   the file's text, look at the `MapFile` it returns, and give it to
   `map_free` when done.

   The text is read a line at a time:

   - A line ends with a line feed. A gap is one or more spaces, tabs or
     carriage returns; gaps separate words, and may start or end a line.
   - `//` outside a setting starts a comment that runs to the end of
     the line. A line with nothing but gaps and a comment is blank.
   - Each brace, setting and face takes a line of its own; a brace's
     line may also hold a comment.
   - A setting is `"key" "value"`, with an optional gap between the two.
     The value may run over line ends; its closing quote mark is then
     followed by nothing but gaps on its line. Otherwise anything after
     the closing quote mark is ignored. There are no escapes.
   - A face is three points `( x y z )`, a texture name, and the words
     of its alignment.

   The reader never reads past the end of the text. It refuses text
   with a zero byte, a line that is not what its place calls for, a
   setting with no closing quote mark, a key that runs over a line end,
   a face with a coordinate that is not a number or with no texture
   name, a number longer than 511 characters, and an entity or brush
   left open at the end. A face whose alignment is in neither form is
   kept, with its words, and not refused.

   A number is written as C's `strtod` reads it, in the "C" locale: an
   optional sign, digits with an optional decimal point, and an optional
   exponent. Memory comes from `malloc` and goes back through `free`.
   The reader holds no state between calls, so separate calls may run
   on separate threads, while the locale stays "C". */

#ifndef MAP_READER_H
#define MAP_READER_H

#include <stddef.h>

/* Three numbers: a point or a direction. */
typedef struct MapVector {
    double x;
    double y;
    double z;
} MapVector;

/* One setting of an entity. `key` and `value` are C strings, copied
   from the text; a value may hold line ends. `brushes_before` is how
   many of the entity's brushes come before this setting in the text,
   since settings may come after some brushes. `line` is the line the
   setting starts on, counting from 1. */
typedef struct MapSetting {
    char *key;
    char *value;
    long brushes_before;
    unsigned long line;
} MapSetting;

/* The two forms a face's alignment may take, and a third for words
   that are in neither form. */
typedef enum MapAlignmentForm {
    MAP_ALIGNMENT_STANDARD,
    MAP_ALIGNMENT_VALVE_220,
    MAP_ALIGNMENT_OTHER
} MapAlignmentForm;

/* How a texture lies on a face.

   The standard form holds five numbers: `s_offset`, `t_offset`,
   `rotation`, `s_scale` and `t_scale`, in that order; the axes are
   zeros. The Valve 220 form holds `[ s_axis s_offset ] [ t_axis
   t_offset ] rotation s_scale t_scale`, fifteen words in all. In the
   other form, every number is zero. Offsets are in texels, the rotation
   in degrees, and the scales in world units per texel.

   In place of a number, a word `1.#INF00` gives infinity and `1.#QNAN`
   gives NaN, each with an optional minus sign.

   `words` is every word after the texture name, as the line holds
   them, gaps between them included, so that a face in the other form
   loses nothing. */
typedef struct MapAlignment {
    MapAlignmentForm form;
    MapVector s_axis;
    double s_offset;
    MapVector t_axis;
    double t_offset;
    double rotation;
    double s_scale;
    double t_scale;
    char *words;
} MapAlignment;

/* One face of a brush: three points on its plane, clockwise seen from
   outside the brush, its texture name, and its alignment. */
typedef struct MapFace {
    MapVector points[3];
    char *texture;
    MapAlignment alignment;
    unsigned long line;
} MapFace;

/* One brush, with its faces. `line` is the line of its opening brace. */
typedef struct MapBrush {
    long face_count;
    MapFace *faces;
    unsigned long line;
} MapBrush;

/* One entity, with its settings and brushes. `line` is the line of its
   opening brace. */
typedef struct MapEntity {
    long setting_count;
    MapSetting *settings;
    long brush_count;
    MapBrush *brushes;
    unsigned long line;
} MapEntity;

/* A whole `.map` file. Every pointer to an array is NULL when its count
   is 0. */
typedef struct MapFile {
    long entity_count;
    MapEntity *entities;
} MapFile;

/* Why a file was refused, and where. `fault` is a sentence in English,
   such as "a setting's value is never closed". `line` is the line the
   fault was found on, counting from 1. */
typedef struct MapProblem {
    const char *fault;
    unsigned long line;
} MapProblem;

/* Reads the `length` bytes at `text` as a `.map` file. The text needs
   no zero byte after it.

   Returns the file read, which the caller frees with `map_free`. The
   result keeps no pointer to `text`. Returns NULL when the file is
   refused or memory runs out, and then, when `problem` is not NULL,
   fills it in; "out of memory" is the fault when memory runs out. */
MapFile *map_read(const char *text, unsigned long length, MapProblem *problem);

/* Frees a file that `map_read` returned, and everything in it. Does
   nothing when `file` is NULL. */
void map_free(MapFile *file);

#endif /* MAP_READER_H */

#ifdef MAP_READER_IMPLEMENTATION

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* Where the reader is in the text, the entity and brush being read,
   and the first fault it found. `entity` is NULL between entities, and
   `brush` is NULL outside a brush. Each room is how many items the
   array being added to has space for. */
typedef struct MapReader {
    const char *text;
    unsigned long length;
    unsigned long line;
    const char *fault;
    unsigned long fault_line;
    MapFile *file;
    MapEntity *entity;
    MapBrush *brush;
    long entity_room;
    long setting_room;
    long brush_room;
    long face_room;
} MapReader;

/* The longest number the reader takes, in characters. */
static const unsigned long map_reader_number_limit = 511;

/* Records why the file is refused, keeping the first fault only.
   Always returns 0, so that a caller can write `return
   map_reader_fail(...)`. */
static int map_reader_fail(MapReader *reader, const char *fault)
{
    if (reader->fault == NULL) {
        reader->fault = fault;
        reader->fault_line = reader->line;
    }
    return 0;
}

/* Returns 1 for the characters that make a gap. */
static int map_reader_is_gap(char character)
{
    return character == ' ' || character == '\t' || character == '\r';
}

/* Returns 1 for a decimal digit. */
static int map_reader_is_digit(char character)
{
    return character >= '0' && character <= '9';
}

/* Copies `length` bytes at `start` into a new C string. Returns NULL,
   after recording the fault, when memory runs out. */
static char *map_reader_copy(
    MapReader *reader, const char *start, unsigned long length)
{

    char *copy = (char *)malloc((size_t)length + 1);

    if (copy == NULL) {
        map_reader_fail(reader, "out of memory");
        return NULL;
    }
    memcpy(copy, start, (size_t)length);
    copy[length] = 0;
    return copy;
}

/* Makes room for one more item in an array of `count` items of `size`
   bytes, doubling its room when full and setting the new room to zeros,
   so that every item not yet filled holds zeros. Returns the array,
   which may have moved, or NULL, after recording the fault, when memory
   runs out; the old array is then unchanged. */
static void *map_reader_make_room(
    MapReader *reader, void *items, long count, long *room, size_t size)
{

    char *larger = (char *)items;
    long new_room;

    if (count == *room) {
        new_room = *room == 0 ? 8 : *room * 2;
        larger = (char *)realloc(items, (size_t)new_room * size);
        if (larger == NULL) {
            map_reader_fail(reader, "out of memory");
            return NULL;
        }
        memset(
            larger + (size_t)*room * size,
            0,
            (size_t)(new_room - *room) * size);
        *room = new_room;
    }
    return larger;
}

/* Returns 1 when the `length` characters at `word` are a number: an
   optional sign, digits with an optional decimal point, at least one
   digit in all, and an optional exponent. */
static int map_reader_is_number(const char *word, unsigned long length)
{

    unsigned long i = 0;
    unsigned long digits = 0;

    if (i < length && (word[i] == '+' || word[i] == '-')) {
        i++;
    }
    while (i < length && map_reader_is_digit(word[i])) {
        i++;
        digits++;
    }
    if (i < length && word[i] == '.') {
        i++;
        while (i < length && map_reader_is_digit(word[i])) {
            i++;
            digits++;
        }
    }
    if (digits == 0) {
        return 0;
    }
    if (i < length && (word[i] == 'e' || word[i] == 'E')) {
        i++;
        if (i < length && (word[i] == '+' || word[i] == '-')) {
            i++;
        }
        digits = 0;
        while (i < length && map_reader_is_digit(word[i])) {
            i++;
            digits++;
        }
        if (digits == 0) {
            return 0;
        }
    }
    return i == length;
}

/* Reads the `length` characters at `word` as a number into `value`.
   Returns 0, after recording `fault`, when they are not one, and also
   when the word is longer than the limit. */
static int map_reader_number(
    MapReader *reader,
    const char *word,
    unsigned long length,
    double *value,
    const char *fault)
{

    char copy[512];

    if (!map_reader_is_number(word, length)) {
        return map_reader_fail(reader, fault);
    }
    if (length > map_reader_number_limit) {
        return map_reader_fail(reader, "a number is too long to read");
    }
    memcpy(copy, word, (size_t)length);
    copy[length] = 0;
    *value = strtod(copy, NULL);
    return 1;
}

/* Returns 1 when the `length` characters at `word` are `expected`. */
static int map_reader_word_is(
    const char *word, unsigned long length, const char *expected)
{
    return strlen(expected) == length && memcmp(word, expected, length) == 0;
}

/* Reads one alignment number: a number, or one of the words that stand
   for infinity and NaN. Returns 0 when the word is neither. Records no
   fault, since an alignment in neither form is kept, not refused. */
static int map_reader_alignment_number(
    const char *word, unsigned long length, double *value)
{

    char copy[512];
    double infinity = HUGE_VAL;
    int negative = length != 0 && word[0] == '-';
    const char *unsigned_word = negative ? word + 1 : word;
    unsigned long unsigned_length = negative ? length - 1 : length;

    if (map_reader_word_is(unsigned_word, unsigned_length, "1.#INF00")) {
        *value = negative ? -infinity : infinity;
        return 1;
    }
    if (map_reader_word_is(unsigned_word, unsigned_length, "1.#QNAN")) {
        /* Infinity take infinity is NaN under IEEE 754. */
        *value = infinity - infinity;
        return 1;
    }
    if (length > map_reader_number_limit || !map_reader_is_number(
        word, length)) {
        return 0;
    }
    memcpy(copy, word, (size_t)length);
    copy[length] = 0;
    *value = strtod(copy, NULL);
    return 1;
}

/* The words of one face's alignment, as places in the line. Sixteen is
   one more than the longer form takes, enough to tell that a line holds
   too many words for either. */
typedef struct MapReaderWords {
    const char *starts[16];
    unsigned long lengths[16];
    int count;
} MapReaderWords;

/* Reads the standard form from the words. Returns 0 when they are not
   in it. */
static int map_reader_standard_form(
    const MapReaderWords *words, MapAlignment *alignment)
{

    double *numbers[5];
    int i;

    numbers[0] = &alignment->s_offset;
    numbers[1] = &alignment->t_offset;
    numbers[2] = &alignment->rotation;
    numbers[3] = &alignment->s_scale;
    numbers[4] = &alignment->t_scale;
    if (words->count != 5) {
        return 0;
    }
    for (i = 0; i < 5; i++) {
        if (!map_reader_alignment_number(
                words->starts[i], words->lengths[i], numbers[i])) {
            return 0;
        }
    }
    return 1;
}

/* Reads the Valve 220 form from the words. Returns 0 when they are not
   in it. */
static int map_reader_valve_220_form(
    const MapReaderWords *words, MapAlignment *alignment)
{

    double *numbers[15];
    int i;

    numbers[0] = NULL;
    numbers[1] = &alignment->s_axis.x;
    numbers[2] = &alignment->s_axis.y;
    numbers[3] = &alignment->s_axis.z;
    numbers[4] = &alignment->s_offset;
    numbers[5] = NULL;
    numbers[6] = NULL;
    numbers[7] = &alignment->t_axis.x;
    numbers[8] = &alignment->t_axis.y;
    numbers[9] = &alignment->t_axis.z;
    numbers[10] = &alignment->t_offset;
    numbers[11] = NULL;
    numbers[12] = &alignment->rotation;
    numbers[13] = &alignment->s_scale;
    numbers[14] = &alignment->t_scale;
    if (words->count != 15) {
        return 0;
    }
    for (i = 0; i < 15; i++) {
        if (numbers[i] == NULL) {
            /* Words 0 and 6 open a bracket, and 5 and 11 close one. */
            if (!map_reader_word_is(
                words->starts[i],
                words->lengths[i],
                (i == 0 || i == 6) ? "[" : "]")) {
                return 0;
            }
        } else if (!map_reader_alignment_number(
                       words->starts[i], words->lengths[i], numbers[i])) {
            return 0;
        }
    }
    return 1;
}

/* Reads a face's alignment from the `length` characters at `start`, the
   line after the texture name, with no gaps at either end. */
static int map_reader_alignment(
    MapReader *reader,
    const char *start,
    unsigned long length,
    MapAlignment *alignment)
{

    MapReaderWords words;
    unsigned long i = 0;

    words.count = 0;
    alignment->words = map_reader_copy(reader, start, length);
    if (alignment->words == NULL) {
        return 0;
    }
    while (i < length && words.count < 16) {
        while (i < length && map_reader_is_gap(start[i])) {
            i++;
        }
        if (i == length) {
            break;
        }
        words.starts[words.count] = start + i;
        while (i < length && !map_reader_is_gap(start[i])) {
            i++;
        }
        words.lengths[words.count] = (unsigned long)(start + i
            - words.starts[words.count]);
        words.count++;
    }
    if (map_reader_valve_220_form(&words, alignment)) {
        alignment->form = MAP_ALIGNMENT_VALVE_220;
        return 1;
    }
    if (map_reader_standard_form(&words, alignment)) {
        alignment->form = MAP_ALIGNMENT_STANDARD;
        return 1;
    }
    /* A form tried first may have set some numbers before it failed. */
    memset(&alignment->s_axis, 0, sizeof alignment->s_axis);
    memset(&alignment->t_axis, 0, sizeof alignment->t_axis);
    alignment->s_offset = 0;
    alignment->t_offset = 0;
    alignment->rotation = 0;
    alignment->s_scale = 0;
    alignment->t_scale = 0;
    alignment->form = MAP_ALIGNMENT_OTHER;
    return 1;
}

/* Moves `*at` past any gaps before `end`. */
static void map_reader_skip_gaps(const char **at, const char *end)
{
    while (*at < end && map_reader_is_gap(**at)) {
        (*at)++;
    }
}

/* Reads one point, `( x y z )`, from `*at`, and moves `*at` past it. A
   coordinate ends at a gap or at the closing bracket. */
static int map_reader_point(
    MapReader *reader, const char **at, const char *end, MapVector *point)
{

    double *coordinates[3];
    const char *word;
    int axis;

    coordinates[0] = &point->x;
    coordinates[1] = &point->y;
    coordinates[2] = &point->z;
    map_reader_skip_gaps(at, end);
    if (*at == end || **at != '(') {
        return map_reader_fail(reader, "a face's point does not open with (");
    }
    (*at)++;
    for (axis = 0; axis < 3; axis++) {
        map_reader_skip_gaps(at, end);
        word = *at;
        while (*at < end && !map_reader_is_gap(**at) && **at != ')') {
            (*at)++;
        }
        if (!map_reader_number(
            reader,
            word,
            (unsigned long)(*at - word),
            coordinates[axis],
            "a face's coordinate is not a number")) {
            return 0;
        }
    }
    map_reader_skip_gaps(at, end);
    if (*at == end || **at != ')') {
        return map_reader_fail(reader, "a face's point does not close with )");
    }
    (*at)++;
    return 1;
}

/* Reads a face from a line that runs from `start` to `end`, with no
   gaps at either end, and adds it to the brush being read. */
static int map_reader_face(
    MapReader *reader, const char *start, const char *end)
{

    MapBrush *brush = reader->brush;
    MapFace *face;
    void *larger;
    const char *at = start;
    const char *texture;
    int i;

    larger = map_reader_make_room(
        reader,
        brush->faces,
        brush->face_count,
        &reader->face_room,
        sizeof *brush->faces);
    if (larger == NULL) {
        return 0;
    }
    brush->faces = (MapFace *)larger;
    face = &brush->faces[brush->face_count];
    brush->face_count++;
    face->line = reader->line;
    for (i = 0; i < 3; i++) {
        if (!map_reader_point(reader, &at, end, &face->points[i])) {
            return 0;
        }
    }
    map_reader_skip_gaps(&at, end);
    texture = at;
    while (at < end && !map_reader_is_gap(*at)) {
        at++;
    }
    if (at == texture) {
        return map_reader_fail(reader, "a face has no texture name");
    }
    face->texture = map_reader_copy(
        reader, texture, (unsigned long)(at - texture));
    if (face->texture == NULL) {
        return 0;
    }
    map_reader_skip_gaps(&at, end);
    return map_reader_alignment(
        reader, at, (unsigned long)(end - at), &face->alignment);
}

/* Reads a setting that opens with the quote mark at `offset`, adds it
   to the entity being read, and returns the offset of the next line.
   The value may run over line ends, which are counted into the
   reader's line. Returns 0, after recording the fault, when the
   setting is refused. */
static unsigned long map_reader_setting(MapReader *reader, unsigned long offset)
{

    MapEntity *entity = reader->entity;
    MapSetting *setting;
    void *larger;
    const char *text = reader->text;
    unsigned long length = reader->length;
    unsigned long key_start = offset + 1;
    unsigned long at = key_start;
    unsigned long value_start;
    unsigned long line_ends = 0;

    while (at < length && text[at] != '"' && text[at] != '\n') {
        at++;
    }
    if (at == length || text[at] == '\n') {
        map_reader_fail(reader, "a setting's key is not closed on its line");
        return 0;
    }
    larger = map_reader_make_room(
        reader,
        entity->settings,
        entity->setting_count,
        &reader->setting_room,
        sizeof *entity->settings);
    if (larger == NULL) {
        return 0;
    }
    entity->settings = (MapSetting *)larger;
    setting = &entity->settings[entity->setting_count];
    entity->setting_count++;
    setting->line = reader->line;
    setting->brushes_before = entity->brush_count;
    setting->key = map_reader_copy(reader, text + key_start, at - key_start);
    if (setting->key == NULL) {
        return 0;
    }

    at++;
    while (at < length && map_reader_is_gap(text[at])) {
        at++;
    }
    if (at == length || text[at] != '"') {
        map_reader_fail(reader, "a setting's key is not followed by a value");
        return 0;
    }
    value_start = at + 1;
    at = value_start;
    while (at < length && text[at] != '"') {
        if (text[at] == '\n') {
            line_ends++;
        }
        at++;
    }
    if (at == length) {
        map_reader_fail(reader, "a setting's value is never closed");
        return 0;
    }
    setting->value = map_reader_copy(
        reader, text + value_start, at - value_start);
    if (setting->value == NULL) {
        return 0;
    }

    /* Past the closing quote mark to the end of its line. After a value
       that runs over line ends, only gaps may follow it. */
    at++;
    while (at < length && text[at] != '\n') {
        if (line_ends != 0 && !map_reader_is_gap(text[at])) {
            reader->line += line_ends;
            map_reader_fail(
                reader,
                "a value that runs over lines is followed by more than gaps");
            return 0;
        }
        at++;
    }
    reader->line += line_ends;
    return at < length ? at + 1 : at;
}

/* Reads one line that holds something, from `start` to `end`, with no
   gaps at either end and no comment, by what the reader is inside. */
static int map_reader_line(
    MapReader *reader, const char *start, const char *end)
{

    MapFile *file = reader->file;
    MapEntity *entity = reader->entity;
    void *larger;
    int opens = end - start == 1 && *start == '{';
    int closes = end - start == 1 && *start == '}';

    if (entity == NULL) {
        if (!opens) {
            return map_reader_fail(reader, "expected { to open an entity");
        }
        larger = map_reader_make_room(
            reader,
            file->entities,
            file->entity_count,
            &reader->entity_room,
            sizeof *file->entities);
        if (larger == NULL) {
            return 0;
        }
        file->entities = (MapEntity *)larger;
        reader->entity = &file->entities[file->entity_count];
        file->entity_count++;
        reader->entity->line = reader->line;
        reader->setting_room = 0;
        reader->brush_room = 0;
        return 1;
    }

    if (reader->brush == NULL) {
        if (closes) {
            reader->entity = NULL;
            return 1;
        }
        if (!opens) {
            return map_reader_fail(reader, "expected a setting, { or }");
        }
        larger = map_reader_make_room(
            reader,
            entity->brushes,
            entity->brush_count,
            &reader->brush_room,
            sizeof *entity->brushes);
        if (larger == NULL) {
            return 0;
        }
        entity->brushes = (MapBrush *)larger;
        reader->brush = &entity->brushes[entity->brush_count];
        entity->brush_count++;
        reader->brush->line = reader->line;
        reader->face_room = 0;
        return 1;
    }

    if (closes) {
        reader->brush = NULL;
        return 1;
    }
    if (*start != '(') {
        return map_reader_fail(reader, "expected a face or }");
    }
    return map_reader_face(reader, start, end);
}

/* Reads every line of the text. A line opening with a quote mark is a
   setting, read whole, since its value may hold `//` and line ends.
   Any other line loses its comment, and is read when anything is left
   of it. */
static int map_reader_text(MapReader *reader)
{

    const char *text = reader->text;
    unsigned long offset = 0;
    unsigned long line_end;
    const char *start;
    const char *end;
    const char *at;

    if (memchr(text, 0, (size_t)reader->length) != NULL) {
        return map_reader_fail(reader, "the text holds a zero byte");
    }
    while (offset < reader->length) {
        line_end = offset;
        while (line_end < reader->length && text[line_end] != '\n') {
            line_end++;
        }
        start = text + offset;
        end = text + line_end;
        map_reader_skip_gaps(&start, end);

        if (start < end && *start == '"') {
            if (reader->entity == NULL) {
                return map_reader_fail(reader, "expected { to open an entity");
            }
            if (reader->brush != NULL) {
                return map_reader_fail(reader, "expected a face or }");
            }
            offset = map_reader_setting(reader, (unsigned long)(start - text));
            if (offset == 0) {
                return 0;
            }
            reader->line++;
            continue;
        }

        for (at = start; at + 1 < end; at++) {
            if (at[0] == '/' && at[1] == '/') {
                end = at;
                break;
            }
        }
        while (end > start && map_reader_is_gap(end[-1])) {
            end--;
        }
        if (start < end && !map_reader_line(reader, start, end)) {
            return 0;
        }
        offset = line_end < reader->length ? line_end + 1 : line_end;
        reader->line++;
    }

    if (reader->brush != NULL) {
        reader->line = reader->brush->line;
        return map_reader_fail(reader, "a brush is never closed");
    }
    if (reader->entity != NULL) {
        reader->line = reader->entity->line;
        return map_reader_fail(reader, "an entity is never closed");
    }
    return 1;
}

MapFile *map_read(const char *text, unsigned long length, MapProblem *problem)
{

    MapReader reader;
    MapFile *file;

    memset(&reader, 0, sizeof reader);
    reader.text = text;
    reader.length = length;
    reader.line = 1;
    file = (MapFile *)calloc(1, sizeof *file);
    reader.file = file;
    if (file == NULL) {
        map_reader_fail(&reader, "out of memory");
    } else if (!map_reader_text(&reader)) {
        map_free(file);
        file = NULL;
    }
    if (file == NULL && problem != NULL) {
        problem->fault = reader.fault;
        problem->line = reader.fault_line;
    }
    return file;
}

void map_free(MapFile *file)
{

    long i;
    long j;
    long k;
    MapEntity *entity;
    MapBrush *brush;

    if (file == NULL) {
        return;
    }
    for (i = 0; i < file->entity_count; i++) {
        entity = &file->entities[i];
        for (j = 0; j < entity->setting_count; j++) {
            free(entity->settings[j].key);
            free(entity->settings[j].value);
        }
        free(entity->settings);
        for (j = 0; j < entity->brush_count; j++) {
            brush = &entity->brushes[j];
            for (k = 0; k < brush->face_count; k++) {
                free(brush->faces[k].texture);
                free(brush->faces[k].alignment.words);
            }
            free(brush->faces);
        }
        free(entity->brushes);
    }
    free(file->entities);
    free(file);
}

#endif /* MAP_READER_IMPLEMENTATION */
