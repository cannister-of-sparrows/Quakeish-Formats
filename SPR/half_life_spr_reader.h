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


/* half_life_spr_reader.h: a reference reader for Half-Life's `.spr`
   sprites: version 2, magic `IDSP`, which Valve's `sprgen` writes for
   Half-Life and the games built on it.

   This header reads a whole sprite file, already in memory, into plain
   structs: the header, the colours and the frames, with every
   picture. It reads
   only; it has no writer. Every number in the file is little-endian,
   with no padding between fields. The structs hold the fields in the
   order the file holds them.

   To use it, write

       #define HALF_LIFE_SPR_READER_IMPLEMENTATION
       #include "half_life_spr_reader.h"

   in exactly one C file. Every other file includes the header without
   the define, and gets only the declarations. Then call
   `half_life_spr_read` with the file's bytes, look at the `HalfLifeSprFile` it
   returns, and give it to `half_life_spr_free` when done.

   A single frame is held as a frame group of one frame with no
   intervals. Each group keeps the `type` the file gives it: 0 for a
   single frame, and any other value for a group, as the game reads it.
   A picture's pixels are positions in the sprite's own colours.

   Valve's `sprgen`, given `-no16bit`, writes version 2 files with no
   colours, and nothing in such a file says so. The reader reads every
   version 2 file as having colours, so it refuses such a file or reads
   it wrongly.

   The reader checks every count and length against the bytes there
   before it reads or allocates anything, and never reads past the end
   of the buffer. It refuses a file whose structure is damaged: a magic
   and version other than `IDSP` and 2, a negative count or frame side,
   and any part that runs past the end of the file. It keeps the values
   of fields as they are, and does not refuse a value outside its usual
   range, such as a sprite type, texture format or sync type it does not
   know, a colour count other than 256, a frame larger than the header's
   sides, or intervals that do not increase. Bytes after the last frame
   are kept as they are.

   It assumes 8-bit bytes, a 32-bit `unsigned int`, and floats in IEEE
   754 form, kept in the same byte order as integers. Numbers are
   decoded from the file byte by byte, so the host's byte order does not
   matter otherwise. Memory comes from `malloc` and goes back through
   `free`. The reader holds no state between calls, so separate calls
   may run on separate threads. */

#ifndef HALF_LIFE_SPR_READER_H
#define HALF_LIFE_SPR_READER_H

/* The types of a frame group, as the file gives them. The game reads
   any value other than 0 as a group. */
enum {
    HALF_LIFE_SPR_TYPE_SINGLE = 0,
    HALF_LIFE_SPR_TYPE_GROUP = 1
};

/* The header, as the file holds it. `magic` is `IDSP`, with no zero.
   `width` and `height` are the largest frame's sides, in pixels. */
typedef struct HalfLifeSprHeader {
    char magic[4];
    long version;
    long type;
    long texture_format;
    float radius;
    long width;
    long height;
    long frame_count;
    float beam_length;
    long sync_type;
} HalfLifeSprHeader;

/* One frame: where its picture's top left corner is from the sprite's
   origin, in units, x to the right and y up, and its picture, `width`
   by `height` bytes, one byte a pixel, in rows from the top. `picture`
   is NULL when it takes no bytes. */
typedef struct HalfLifeSprFrame {
    long origin_x;
    long origin_y;
    long width;
    long height;
    unsigned char *picture;
} HalfLifeSprFrame;

/* A frame, or a group of frames shown in turn. A group's `intervals`
   are `frame_count` times in seconds, each the end of a frame's turn in
   the loop. A single frame has a `frame_count` of 1 and NULL
   `intervals`. */
typedef struct HalfLifeSprFrameGroup {
    long type;
    long frame_count;
    float *intervals;
    HalfLifeSprFrame *frames;
} HalfLifeSprFrameGroup;

/* A whole file: its header, `colour_count` colours of three bytes
   each, red, green and blue, and `frame_count` frame groups. `colours`
   and `frame_groups` are NULL when there are none. `trailing` holds the
   `trailing_length` bytes after the last frame, or is NULL when there
   are none. */
typedef struct HalfLifeSprFile {
    HalfLifeSprHeader header;
    long colour_count;
    unsigned char *colours;
    HalfLifeSprFrameGroup *frame_groups;
    unsigned char *trailing;
    unsigned long trailing_length;
} HalfLifeSprFile;

/* Why a file was refused: a sentence, and the offset from the start of
   the file where the reader found the fault. */
typedef struct HalfLifeSprProblem {
    const char *fault;
    unsigned long offset;
} HalfLifeSprProblem;

/* Reads the `length` bytes at `bytes` as a sprite file. Returns the
   file, or NULL when the file is refused or memory runs out; then, when
   `problem` is not NULL, fills it in, and "out of memory" is the fault
   when memory ran out. The result keeps no pointer to `bytes`. */
HalfLifeSprFile *half_life_spr_read(
    const unsigned char *bytes,
    unsigned long length,
    HalfLifeSprProblem *problem);

/* Frees a file that `half_life_spr_read` returned, and everything in it.
   Does nothing when `file` is NULL. */
void half_life_spr_free(HalfLifeSprFile *file);

#endif /* HALF_LIFE_SPR_READER_H */

#ifdef HALF_LIFE_SPR_READER_IMPLEMENTATION

#include <stdlib.h>
#include <string.h>

/* These fail to compile when a type has another size than the reader
   assumes (see the head comment). */
typedef char half_life_spr_reader_unsigned_int_has_4_bytes[
    sizeof(unsigned int) == 4 ? 1 : -1];
typedef char half_life_spr_reader_float_has_4_bytes[
    sizeof(float) == 4 ? 1 : -1];

/* Where the reader is, and the first fault it found. */
typedef struct HalfLifeSprReader {
    const unsigned char *bytes;
    unsigned long length;
    unsigned long offset;
    const char *fault;
    unsigned long fault_offset;
} HalfLifeSprReader;

/* Records why the file is refused, keeping the first fault only.
   Always returns 0, so that a caller can write `return
   half_life_spr_reader_fail(...)`. */
static int half_life_spr_reader_fail(
    HalfLifeSprReader *reader, const char *fault)
{
    if (reader->fault == NULL) {
        reader->fault = fault;
        reader->fault_offset = reader->offset;
    }
    return 0;
}

/* How many bytes are left after the reader's offset. */
static unsigned long half_life_spr_reader_left(const HalfLifeSprReader *reader)
{
    return reader->length - reader->offset;
}

/* Checks that `count` more bytes are there, and returns a pointer to
   them, moving the offset past them. Returns NULL, after recording the
   fault, when they run past the end. */
static const unsigned char *half_life_spr_reader_take(
    HalfLifeSprReader *reader, unsigned long count)
{

    const unsigned char *at;

    if (count > half_life_spr_reader_left(reader)) {
        half_life_spr_reader_fail(
            reader, "a part runs past the end of the file");
        return NULL;
    }
    at = reader->bytes + reader->offset;
    reader->offset += count;
    return at;
}

/* Decodes the little-endian uint32 at `at`. */
static unsigned long half_life_spr_reader_uint32_at(const unsigned char *at)
{
    return (unsigned long)at[0] | (unsigned long)at[1] << 8
        | (unsigned long)at[2] << 16 | (unsigned long)at[3] << 24;
}

/* Reads a little-endian int32. */
static int half_life_spr_reader_int32(HalfLifeSprReader *reader, long *value)
{

    const unsigned char *at = half_life_spr_reader_take(reader, 4);
    unsigned long bits;

    if (at == NULL) {
        return 0;
    }
    bits = half_life_spr_reader_uint32_at(at);
    *value = bits >= 0x80000000UL
        ? -(long)(0xFFFFFFFFUL - bits) - 1
        : (long)bits;
    return 1;
}

/* Reads a little-endian float. */
static int half_life_spr_reader_float(HalfLifeSprReader *reader, float *value)
{

    const unsigned char *at = half_life_spr_reader_take(reader, 4);
    unsigned int bits;

    if (at == NULL) {
        return 0;
    }
    bits = (unsigned int)half_life_spr_reader_uint32_at(at);
    memcpy(value, &bits, sizeof *value);
    return 1;
}

/* Reads `count` bytes as they are into `bytes`. */
static int half_life_spr_reader_raw(
    HalfLifeSprReader *reader, unsigned char *bytes, unsigned long count)
{

    const unsigned char *at = half_life_spr_reader_take(reader, count);

    if (at == NULL) {
        return 0;
    }
    memcpy(bytes, at, count);
    return 1;
}

/* Allocates `count` items of `size` bytes, set to zero, so that
   `half_life_spr_free` can free a part read only in part. Returns NULL
   without a fault when `count` is 0. The caller has checked that the
   items' bytes are in the file, so `count` times `size` cannot
   overflow. */
static void *half_life_spr_reader_allocate(
    HalfLifeSprReader *reader, unsigned long count, size_t size)
{

    void *items;

    if (count == 0) {
        return NULL;
    }
    items = calloc((size_t)count, size);
    if (items == NULL) {
        half_life_spr_reader_fail(reader, "out of memory");
    }
    return items;
}

/* Refuses a count below 0, or one whose items, each at least
   `smallest` bytes long, would run past the end of the file. */
static int half_life_spr_reader_check_count(
    HalfLifeSprReader *reader, long count, unsigned long smallest)
{
    if (count < 0) {
        return half_life_spr_reader_fail(reader, "a count is negative");
    }
    if ((unsigned long)count > half_life_spr_reader_left(reader) / smallest) {
        return half_life_spr_reader_fail(
            reader, "a part runs past the end of the file");
    }
    return 1;
}

/* Reads the header, refusing a magic and version other than `IDSP` and
   2, and a negative frame count. */
static int half_life_spr_reader_header(
    HalfLifeSprReader *reader, HalfLifeSprHeader *header)
{
    if (!half_life_spr_reader_raw(reader, (unsigned char *)header->magic, 4)
        || !half_life_spr_reader_int32(reader, &header->version)) {
        return 0;
    }
    if (memcmp(header->magic, "IDSP", 4) != 0 || header->version != 2) {
        reader->offset = 0;
        return half_life_spr_reader_fail(
            reader, "the magic and version are not IDSP and 2");
    }
    if (!half_life_spr_reader_int32(reader, &header->type)
        || !half_life_spr_reader_int32(reader, &header->texture_format)
        || !half_life_spr_reader_float(reader, &header->radius)
        || !half_life_spr_reader_int32(reader, &header->width)
        || !half_life_spr_reader_int32(reader, &header->height)
        || !half_life_spr_reader_int32(reader, &header->frame_count)
        || !half_life_spr_reader_float(reader, &header->beam_length)
        || !half_life_spr_reader_int32(reader, &header->sync_type)) {
        return 0;
    }
    if (header->frame_count < 0) {
        reader->offset = 28;
        return half_life_spr_reader_fail(reader, "the frame count is negative");
    }
    return 1;
}

/* Reads the colours: a little-endian int16 count, refused when
   negative, then three bytes for each colour. */
static int half_life_spr_reader_colours(
    HalfLifeSprReader *reader, HalfLifeSprFile *file)
{

    const unsigned char *at = half_life_spr_reader_take(reader, 2);
    unsigned int bits;

    if (at == NULL) {
        return 0;
    }
    bits = (unsigned int)at[0] | (unsigned int)at[1] << 8;
    file->colour_count = bits >= 0x8000U
        ? (long)bits - 0x10000L
        : (long)bits;
    if (file->colour_count < 0) {
        reader->offset -= 2;
        return half_life_spr_reader_fail(
            reader, "the colour count is negative");
    }
    if (!half_life_spr_reader_check_count(reader, file->colour_count, 3)) {
        return 0;
    }
    file->colours = (unsigned char *)half_life_spr_reader_allocate(
        reader, (unsigned long)file->colour_count * 3, 1);
    if (file->colour_count > 0 && file->colours == NULL) {
        return 0;
    }
    return file->colour_count == 0
        || half_life_spr_reader_raw(
            reader, file->colours, (unsigned long)file->colour_count * 3);
}

/* Reads `count` intervals into a new array. */
static int half_life_spr_reader_intervals(
    HalfLifeSprReader *reader, float **intervals, long count)
{

    long i;

    if (!half_life_spr_reader_check_count(reader, count, 4)) {
        return 0;
    }
    *intervals = (float *)half_life_spr_reader_allocate(
        reader, (unsigned long)count, sizeof **intervals);
    if (count > 0 && *intervals == NULL) {
        return 0;
    }
    for (i = 0; i < count; i++) {
        if (!half_life_spr_reader_float(reader, &(*intervals)[i])) {
            return 0;
        }
    }
    return 1;
}

/* Reads one frame: where it lies, its sides and its picture, refusing
   a negative side, and a picture that runs past the end without
   multiplying first, so that its length cannot overflow. */
static int half_life_spr_reader_frame(
    HalfLifeSprReader *reader, HalfLifeSprFrame *frame)
{

    unsigned long length;

    if (!half_life_spr_reader_int32(reader, &frame->origin_x)
        || !half_life_spr_reader_int32(reader, &frame->origin_y)
        || !half_life_spr_reader_int32(reader, &frame->width)
        || !half_life_spr_reader_int32(reader, &frame->height)) {
        return 0;
    }
    if (frame->width < 0 || frame->height < 0) {
        reader->offset -= 8;
        return half_life_spr_reader_fail(reader, "a frame's side is negative");
    }
    if (frame->height != 0
        && (unsigned long)frame->width
            > half_life_spr_reader_left(
                reader) / (unsigned long)frame->height) {
        return half_life_spr_reader_fail(
            reader, "a frame's picture runs past the end of the file");
    }
    length = (unsigned long)frame->width * (unsigned long)frame->height;
    frame->picture =
        (unsigned char *)half_life_spr_reader_allocate(reader, length, 1);
    if (frame->picture == NULL) {
        return length == 0;
    }
    return half_life_spr_reader_raw(reader, frame->picture, length);
}

/* Reads the frames: single frames and frame groups. */
static int half_life_spr_reader_frames(
    HalfLifeSprReader *reader, HalfLifeSprFile *file)
{

    long count = file->header.frame_count;
    long i;
    long j;

    if (!half_life_spr_reader_check_count(reader, count, 4)) {
        return 0;
    }
    file->frame_groups = (HalfLifeSprFrameGroup *)half_life_spr_reader_allocate(
        reader, (unsigned long)count, sizeof *file->frame_groups);
    if (count > 0 && file->frame_groups == NULL) {
        return 0;
    }
    for (i = 0; i < count; i++) {
        HalfLifeSprFrameGroup *group = &file->frame_groups[i];
        if (!half_life_spr_reader_int32(reader, &group->type)) {
            return 0;
        }
        if (group->type == HALF_LIFE_SPR_TYPE_SINGLE) {
            group->frame_count = 1;
        } else if (!half_life_spr_reader_int32(reader, &group->frame_count)
            || !half_life_spr_reader_intervals(
                reader, &group->intervals, group->frame_count)) {
            return 0;
        }
        if (!half_life_spr_reader_check_count(reader, group->frame_count, 16)) {
            return 0;
        }
        group->frames = (HalfLifeSprFrame *)half_life_spr_reader_allocate(
            reader, (unsigned long)group->frame_count, sizeof *group->frames);
        if (group->frame_count > 0 && group->frames == NULL) {
            return 0;
        }
        for (j = 0; j < group->frame_count; j++) {
            if (!half_life_spr_reader_frame(reader, &group->frames[j])) {
                return 0;
            }
        }
    }
    return 1;
}

/* Reads the whole file in order, and keeps any bytes after the last
   frame. */
static int half_life_spr_reader_file(
    HalfLifeSprReader *reader, HalfLifeSprFile *file)
{

    unsigned long left;

    if (!half_life_spr_reader_header(reader, &file->header)
        || !half_life_spr_reader_colours(reader, file)
        || !half_life_spr_reader_frames(reader, file)) {
        return 0;
    }
    left = half_life_spr_reader_left(reader);
    file->trailing_length = left;
    file->trailing =
        (unsigned char *)half_life_spr_reader_allocate(reader, left, 1);
    if (left > 0 && file->trailing == NULL) {
        return 0;
    }
    return left == 0 || half_life_spr_reader_raw(reader, file->trailing, left);
}

HalfLifeSprFile *half_life_spr_read(
    const unsigned char *bytes,
    unsigned long length,
    HalfLifeSprProblem *problem)
{

    HalfLifeSprReader reader;
    HalfLifeSprFile *file;

    reader.bytes = bytes;
    reader.length = length;
    reader.offset = 0;
    reader.fault = NULL;
    reader.fault_offset = 0;
    file = (HalfLifeSprFile *)calloc(1, sizeof *file);
    if (file == NULL) {
        half_life_spr_reader_fail(&reader, "out of memory");
    } else if (!half_life_spr_reader_file(&reader, file)) {
        half_life_spr_free(file);
        file = NULL;
    }
    if (file == NULL && problem != NULL) {
        problem->fault = reader.fault;
        problem->offset = reader.fault_offset;
    }
    return file;
}

void half_life_spr_free(HalfLifeSprFile *file)
{

    long i;
    long j;

    if (file == NULL) {
        return;
    }
    if (file->frame_groups != NULL) {
        for (i = 0; i < file->header.frame_count; i++) {
            HalfLifeSprFrameGroup *group = &file->frame_groups[i];
            if (group->frames != NULL) {
                for (j = 0; j < group->frame_count; j++) {
                    free(group->frames[j].picture);
                }
                free(group->frames);
            }
            free(group->intervals);
        }
        free(file->frame_groups);
    }
    free(file->colours);
    free(file->trailing);
    free(file);
}

#endif /* HALF_LIFE_SPR_READER_IMPLEMENTATION */
