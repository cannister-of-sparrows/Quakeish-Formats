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

/* pointfile_reader.h: a reference reader for the `.pts` pointfile that
   the map compilers of Quake and Half-Life write when a map leaks.

   This header reads a whole pointfile, already in memory, into plain
   structs: the points, in the order of the file's lines. It reads
   only; it has no writer.

   To use it, write

       #define POINTFILE_READER_IMPLEMENTATION
       #include "pointfile_reader.h"

   in exactly one C file. Every other file includes the header without
   the define, and gets only the declarations. Then call
   `pointfile_read` with the file's text, look at the `PointfileFile`
   it returns, and give it to `pointfile_free` when done.

   The text is read a line at a time:

   - A line ends with a line feed. The last line may have no line end.
   - A gap is one or more spaces, tabs or carriage returns; gaps
     separate words, and may start or end a line.
   - A line with nothing but gaps is blank, and is passed over.
   - Any other line is a point: three numbers, x y z.

   Most compilers write each number as `%f` does, such as `-12.500000`;
   ericw-tools 2 writes `-48` and `5.950795411990839e-13`. The reader
   takes any number that C's `strtod` reads, in the "C" locale: an
   optional sign, digits with an optional decimal point, and an optional
   exponent.

   The reader keeps every point as its line holds it. It does not
   remove a point written twice, and does not turn the points round,
   so they run in the direction the compiler wrote them. A file with
   no points is read, and has none: a compiler may write an empty
   pointfile.

   The reader never reads past the end of the text. It refuses text
   with a zero byte, a line with fewer or more than three words, a word
   that is not a number, and a number longer than 511 characters.

   Memory comes from `malloc` and goes back through `free`. The reader
   holds no state between calls, so separate calls may run on separate
   threads, while the locale stays "C". */

#ifndef POINTFILE_READER_H
#define POINTFILE_READER_H

/* One point of the way, in map units. `line` is the line the point is
   on, counting from 1. */
typedef struct PointfilePoint {
    double x;
    double y;
    double z;
    unsigned long line;
} PointfilePoint;

/* A whole pointfile: `point_count` points, in the order of the file's
   lines. `points` is NULL when there are none. */
typedef struct PointfileFile {
    long point_count;
    PointfilePoint *points;
} PointfileFile;

/* Why a file was refused, and where. `fault` is a sentence in English,
   such as "a coordinate is not a number". `line` is the line the fault
   was found on, counting from 1. */
typedef struct PointfileProblem {
    const char *fault;
    unsigned long line;
} PointfileProblem;

/* Reads the `length` bytes at `text` as a pointfile. The text needs no
   zero byte after it.

   Returns the file read, which the caller frees with `pointfile_free`.
   The result keeps no pointer to `text`. Returns NULL when the file is
   refused or memory runs out, and then, when `problem` is not NULL,
   fills it in; "out of memory" is the fault when memory runs out. */
PointfileFile *pointfile_read(
    const char *text, unsigned long length, PointfileProblem *problem);

/* Frees a file that `pointfile_read` returned, and everything in it.
   Does nothing when `file` is NULL. */
void pointfile_free(PointfileFile *file);

#endif /* POINTFILE_READER_H */

#ifdef POINTFILE_READER_IMPLEMENTATION

#include <limits.h>
#include <stdlib.h>
#include <string.h>

/* Where the reader is in the text, and the first fault it found.
   `point_room` is how many points the file's array has space for. */
typedef struct PointfileReader {
    const char *text;
    unsigned long length;
    unsigned long line;
    const char *fault;
    unsigned long fault_line;
    PointfileFile *file;
    long point_room;
} PointfileReader;

/* The longest number the reader takes, in characters. */
static const unsigned long pointfile_reader_number_limit = 511;

/* Records why the file is refused, keeping the first fault only.
   Always returns 0, so that a caller can write `return
   pointfile_reader_fail(...)`. */
static int pointfile_reader_fail(PointfileReader *reader, const char *fault)
{
    if (reader->fault == NULL) {
        reader->fault = fault;
        reader->fault_line = reader->line;
    }
    return 0;
}

/* Returns 1 for the characters that make a gap. */
static int pointfile_reader_is_gap(char character)
{
    return character == ' ' || character == '\t' || character == '\r';
}

/* Returns 1 for a decimal digit. */
static int pointfile_reader_is_digit(char character)
{
    return character >= '0' && character <= '9';
}

/* Returns 1 when the `length` characters at `word` are a number: an
   optional sign, digits with an optional decimal point, at least one
   digit in all, and an optional exponent. */
static int pointfile_reader_is_number(const char *word, unsigned long length)
{

    unsigned long i = 0;
    unsigned long digits = 0;

    if (i < length && (word[i] == '+' || word[i] == '-')) {
        i++;
    }
    while (i < length && pointfile_reader_is_digit(word[i])) {
        i++;
        digits++;
    }
    if (i < length && word[i] == '.') {
        i++;
        while (i < length && pointfile_reader_is_digit(word[i])) {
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
        while (i < length && pointfile_reader_is_digit(word[i])) {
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
   Returns 0, after recording the fault, when they are not one, and
   also when the word is longer than the limit. */
static int pointfile_reader_number(
    PointfileReader *reader,
    const char *word,
    unsigned long length,
    double *value)
{

    char copy[512];

    if (!pointfile_reader_is_number(word, length)) {
        return pointfile_reader_fail(reader, "a coordinate is not a number");
    }
    if (length > pointfile_reader_number_limit) {
        return pointfile_reader_fail(reader, "a number is too long to read");
    }
    memcpy(copy, word, (size_t)length);
    copy[length] = 0;
    *value = strtod(copy, NULL);
    return 1;
}

/* Makes room for one more point, doubling the array's room when it is
   full. Returns 0, after recording the fault, when memory runs out or
   the array's size in bytes would not fit a `size_t`; the array is
   then unchanged. */
static int pointfile_reader_make_room(PointfileReader *reader)
{

    PointfileFile *file = reader->file;
    PointfilePoint *larger;
    long new_room;

    if (file->point_count < reader->point_room) {
        return 1;
    }
    if (reader->point_room > LONG_MAX / 2) {
        return pointfile_reader_fail(reader, "out of memory");
    }
    new_room = reader->point_room == 0 ? 64 : reader->point_room * 2;
    if ((size_t)new_room > (size_t)-1 / sizeof *file->points) {
        return pointfile_reader_fail(reader, "out of memory");
    }
    larger = (PointfilePoint *)realloc(
        file->points, (size_t)new_room * sizeof *file->points);
    if (larger == NULL) {
        return pointfile_reader_fail(reader, "out of memory");
    }
    file->points = larger;
    reader->point_room = new_room;
    return 1;
}

/* Reads a point from a line that runs from `start` to `end`, with no
   gaps at either end and at least one character, and adds it to the
   file. */
static int pointfile_reader_point(
    PointfileReader *reader, const char *start, const char *end)
{

    PointfilePoint point;
    double *coordinates[3];
    const char *at = start;
    const char *word;
    int axis;

    coordinates[0] = &point.x;
    coordinates[1] = &point.y;
    coordinates[2] = &point.z;
    point.line = reader->line;
    for (axis = 0; axis < 3; axis++) {
        while (at < end && pointfile_reader_is_gap(*at)) {
            at++;
        }
        if (at == end) {
            return pointfile_reader_fail(
                reader, "a line has fewer than three numbers");
        }
        word = at;
        while (at < end && !pointfile_reader_is_gap(*at)) {
            at++;
        }
        if (!pointfile_reader_number(
                reader, word, (unsigned long)(at - word), coordinates[axis])) {
            return 0;
        }
    }
    if (at != end) {
        return pointfile_reader_fail(
            reader, "a line has more than three numbers");
    }
    if (!pointfile_reader_make_room(reader)) {
        return 0;
    }
    reader->file->points[reader->file->point_count] = point;
    reader->file->point_count++;
    return 1;
}

/* Reads every line of the text, passing over the blank ones. */
static int pointfile_reader_text(PointfileReader *reader)
{

    const char *text = reader->text;
    unsigned long offset = 0;
    unsigned long line_end;
    const char *start;
    const char *end;

    if (reader->length != 0
        && memchr(text, 0, (size_t)reader->length) != NULL) {
        return pointfile_reader_fail(reader, "the text holds a zero byte");
    }
    while (offset < reader->length) {
        line_end = offset;
        while (line_end < reader->length && text[line_end] != '\n') {
            line_end++;
        }
        start = text + offset;
        end = text + line_end;
        while (start < end && pointfile_reader_is_gap(*start)) {
            start++;
        }
        while (end > start && pointfile_reader_is_gap(end[-1])) {
            end--;
        }
        if (start < end && !pointfile_reader_point(reader, start, end)) {
            return 0;
        }
        offset = line_end < reader->length ? line_end + 1 : line_end;
        reader->line++;
    }
    return 1;
}

PointfileFile *pointfile_read(
    const char *text, unsigned long length, PointfileProblem *problem)
{

    PointfileReader reader;
    PointfileFile *file;

    memset(&reader, 0, sizeof reader);
    reader.text = text;
    reader.length = length;
    reader.line = 1;
    file = (PointfileFile *)calloc(1, sizeof *file);
    reader.file = file;
    if (file == NULL) {
        pointfile_reader_fail(&reader, "out of memory");
    } else if (!pointfile_reader_text(&reader)) {
        pointfile_free(file);
        file = NULL;
    }
    if (file == NULL && problem != NULL) {
        problem->fault = reader.fault;
        problem->line = reader.fault_line;
    }
    return file;
}

void pointfile_free(PointfileFile *file)
{
    if (file == NULL) {
        return;
    }
    free(file->points);
    free(file);
}

#endif /* POINTFILE_READER_IMPLEMENTATION */
