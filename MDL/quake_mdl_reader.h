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


/* quake_mdl_reader.h: a reference reader for Quake's `.mdl` models:
   version 6, magic `IDPO`, which Quake and Hexen II write; version 3,
   magic `IDPO`, from QTest; and version 50, magic `RAPO`, from Hexen
   II's mission pack.

   This header reads a whole model file, already in memory, into plain
   structs: the header, the skins, the texture coordinates, the
   triangles and the frames, with every picture and every vertex. It
   reads only; it has no writer. Every number in the file is
   little-endian, with no padding between fields. The structs hold the
   fields in the order the file holds them.

   To use it, write

       #define QUAKE_MDL_READER_IMPLEMENTATION
       #include "quake_mdl_reader.h"

   in exactly one C file. Every other file includes the header without
   the define, and gets only the declarations. Then call
   `quake_mdl_read` with the file's bytes, look at the `QuakeMdlFile` it
   returns, and give it to `quake_mdl_free` when done.
   `quake_mdl_position` turns a packed vertex into a position.

   A single skin is held as a skin group of one picture with no
   intervals, and a single frame as a frame group of one frame with no
   intervals and no box of its own; each group keeps the `type` the
   file gives it. In versions 3 and 6, where a triangle's corners name
   a vertex and the texture coordinate with the same number, a
   triangle's `texture_coordinates` are its `vertices`, and the header's
   `texture_coordinate_count` is its `vertex_count`.

   A frame's name is 16 bytes: the name, a zero, and then whatever the
   writing tool's memory held. The reader keeps every name as its 16
   bytes. Version 3 frames have no name; theirs are 16 zeros.

   The reader checks every count and length against the bytes there
   before it reads or allocates anything, and never reads past the end
   of the buffer. It refuses a file whose structure is damaged: a magic
   and version other than those above, a negative count or skin side, a
   skin or frame type other than 0 and 1, any part that runs past the
   end of the file, and a triangle corner that names a vertex or a
   texture coordinate that does not exist. It keeps the values of
   fields as they are, and does not refuse a value outside its usual
   range, such as a normal past 161, a texture coordinate outside the
   skin, or intervals that do not increase. Bytes after the last frame
   are kept as they are.

   It assumes 8-bit bytes, a 32-bit `unsigned int`, and floats in IEEE
   754 form, kept in the same byte order as integers. Numbers are
   decoded from the file byte by byte, so the host's byte order does not
   matter otherwise. Memory comes from `malloc` and goes back through
   `free`. The reader holds no state between calls, so separate calls
   may run on separate threads. */

#ifndef QUAKE_MDL_READER_H
#define QUAKE_MDL_READER_H

/* The types of a skin group or a frame group, as the file gives them. */
enum {
    QUAKE_MDL_TYPE_SINGLE = 0,
    QUAKE_MDL_TYPE_GROUP = 1
};

/* The value of `on_seam` for a texture coordinate on the seam between
   the skin's front and back halves. */
enum {
    QUAKE_MDL_ON_SEAM = 0x20
};

/* The header, as the file holds it. `magic` is `IDPO` or `RAPO`, with
   no zero. Version 3 files have no `flags` or `size`; they are 0. In
   versions 3 and 6, `texture_coordinate_count` is `vertex_count`. */
typedef struct QuakeMdlHeader {
    char magic[4];
    long version;
    float scale[3];
    float origin[3];
    float bounding_radius;
    float eye_position[3];
    long skin_count;
    long skin_width;
    long skin_height;
    long vertex_count;
    long triangle_count;
    long frame_count;
    long sync_type;
    long flags;
    float size;
    long texture_coordinate_count;
} QuakeMdlHeader;

/* A skin, or a group of skins shown in turn. `picture_count` pictures
   of `skin_width` by `skin_height` bytes follow each other in
   `pictures`, one byte a pixel, in rows from the top; `pictures` is
   NULL when they take no bytes. A group's `intervals` are
   `picture_count` times in seconds, each the end of a picture's turn
   in the loop; a single skin has a `picture_count` of 1 and NULL
   `intervals`. */
typedef struct QuakeMdlSkinGroup {
    long type;
    long picture_count;
    float *intervals;
    unsigned char *pictures;
} QuakeMdlSkinGroup;

/* A texture coordinate: `s` and `t` are pixels from the skin's left and
   top edges, and `on_seam` is 0 or QUAKE_MDL_ON_SEAM. */
typedef struct QuakeMdlTextureCoordinate {
    long on_seam;
    long s;
    long t;
} QuakeMdlTextureCoordinate;

/* A triangle: `faces_front` is 1 when it faces the front of the model,
   and its three corners name a vertex, 0 to `vertex_count` - 1, and a
   texture coordinate, 0 to `texture_coordinate_count` - 1. */
typedef struct QuakeMdlTriangle {
    long faces_front;
    long vertices[3];
    long texture_coordinates[3];
} QuakeMdlTriangle;

/* A vertex packed into bytes: `position` in steps of the header's
   `scale` from its `origin`, and `normal`, a number in the game's table
   of 162 directions. */
typedef struct QuakeMdlPackedVertex {
    unsigned char position[3];
    unsigned char normal;
} QuakeMdlPackedVertex;

/* One frame: the smallest and largest packed values of its vertices on
   each axis, its name, and `vertex_count` vertices. `vertices` is NULL
   when there are none. */
typedef struct QuakeMdlFrame {
    QuakeMdlPackedVertex minimum;
    QuakeMdlPackedVertex maximum;
    char name[16];
    QuakeMdlPackedVertex *vertices;
} QuakeMdlFrame;

/* A frame, or a group of frames shown in turn. A group's `minimum` and
   `maximum` cover all its frames, and its `intervals` are `frame_count`
   times in seconds, each the end of a frame's turn in the loop. A
   single frame has a `frame_count` of 1, NULL `intervals`, and a
   `minimum` and `maximum` of 0; its own box is in its frame. */
typedef struct QuakeMdlFrameGroup {
    long type;
    long frame_count;
    QuakeMdlPackedVertex minimum;
    QuakeMdlPackedVertex maximum;
    float *intervals;
    QuakeMdlFrame *frames;
} QuakeMdlFrameGroup;

/* A whole file: its header, `skin_count` skin groups,
   `texture_coordinate_count` texture coordinates, `triangle_count`
   triangles and `frame_count` frame groups. Each array is NULL when it
   has nothing in it. `trailing` holds the `trailing_length` bytes after
   the last frame, or is NULL when there are none. */
typedef struct QuakeMdlFile {
    QuakeMdlHeader header;
    QuakeMdlSkinGroup *skin_groups;
    QuakeMdlTextureCoordinate *texture_coordinates;
    QuakeMdlTriangle *triangles;
    QuakeMdlFrameGroup *frame_groups;
    unsigned char *trailing;
    unsigned long trailing_length;
} QuakeMdlFile;

/* Why a file was refused: a sentence, and the offset from the start of
   the file where the reader found the fault. */
typedef struct QuakeMdlProblem {
    const char *fault;
    unsigned long offset;
} QuakeMdlProblem;

/* Reads the `length` bytes at `bytes` as a model file. Returns the
   file, or NULL when the file is refused or memory runs out; then, when
   `problem` is not NULL, fills it in, and "out of memory" is the fault
   when memory ran out. The result keeps no pointer to `bytes`. */
QuakeMdlFile *quake_mdl_read(
    const unsigned char *bytes, unsigned long length, QuakeMdlProblem *problem);

/* Frees a file that `quake_mdl_read` returned, and everything in it.
   Does nothing when `file` is NULL. */
void quake_mdl_free(QuakeMdlFile *file);

/* Gives the position of `vertex` in the game's units: on each axis, the
   header's `origin` plus its `scale` times the packed value. */
void quake_mdl_position(
    const QuakeMdlHeader *header,
    const QuakeMdlPackedVertex *vertex,
    float position[3]);

#endif /* QUAKE_MDL_READER_H */

#ifdef QUAKE_MDL_READER_IMPLEMENTATION

#include <stdlib.h>
#include <string.h>

/* These fail to compile when a type has another size than the reader
   assumes (see the head comment). */
typedef char quake_mdl_reader_unsigned_int_has_4_bytes[
    sizeof(unsigned int) == 4 ? 1 : -1];
typedef char quake_mdl_reader_float_has_4_bytes[sizeof(float) == 4 ? 1 : -1];

/* Where the reader is, and the first fault it found. */
typedef struct QuakeMdlReader {
    const unsigned char *bytes;
    unsigned long length;
    unsigned long offset;
    const char *fault;
    unsigned long fault_offset;
} QuakeMdlReader;

/* Records why the file is refused, keeping the first fault only.
   Always returns 0, so that a caller can write `return
   quake_mdl_reader_fail(...)`. */
static int quake_mdl_reader_fail(QuakeMdlReader *reader, const char *fault)
{
    if (reader->fault == NULL) {
        reader->fault = fault;
        reader->fault_offset = reader->offset;
    }
    return 0;
}

/* How many bytes are left after the reader's offset. */
static unsigned long quake_mdl_reader_left(const QuakeMdlReader *reader)
{
    return reader->length - reader->offset;
}

/* Checks that `count` more bytes are there, and returns a pointer to
   them, moving the offset past them. Returns NULL, after recording the
   fault, when they run past the end. */
static const unsigned char *quake_mdl_reader_take(
    QuakeMdlReader *reader, unsigned long count)
{

    const unsigned char *at;

    if (count > quake_mdl_reader_left(reader)) {
        quake_mdl_reader_fail(reader, "a part runs past the end of the file");
        return NULL;
    }
    at = reader->bytes + reader->offset;
    reader->offset += count;
    return at;
}

/* Decodes the little-endian uint32 at `at`. */
static unsigned long quake_mdl_reader_uint32_at(const unsigned char *at)
{
    return (unsigned long)at[0] | (unsigned long)at[1] << 8
        | (unsigned long)at[2] << 16 | (unsigned long)at[3] << 24;
}

/* Reads a little-endian int32. */
static int quake_mdl_reader_int32(QuakeMdlReader *reader, long *value)
{

    const unsigned char *at = quake_mdl_reader_take(reader, 4);
    unsigned long bits;

    if (at == NULL) {
        return 0;
    }
    bits = quake_mdl_reader_uint32_at(at);
    *value = bits >= 0x80000000UL
        ? -(long)(0xFFFFFFFFUL - bits) - 1
        : (long)bits;
    return 1;
}

/* Reads a little-endian uint16. */
static int quake_mdl_reader_uint16(QuakeMdlReader *reader, long *value)
{

    const unsigned char *at = quake_mdl_reader_take(reader, 2);

    if (at == NULL) {
        return 0;
    }
    *value = (long)((unsigned int)at[0] | (unsigned int)at[1] << 8);
    return 1;
}

/* Reads a little-endian float. */
static int quake_mdl_reader_float(QuakeMdlReader *reader, float *value)
{

    const unsigned char *at = quake_mdl_reader_take(reader, 4);
    unsigned int bits;

    if (at == NULL) {
        return 0;
    }
    bits = (unsigned int)quake_mdl_reader_uint32_at(at);
    memcpy(value, &bits, sizeof *value);
    return 1;
}

/* Reads `count` floats. */
static int quake_mdl_reader_floats(
    QuakeMdlReader *reader, float *values, int count)
{

    int i;

    for (i = 0; i < count; i++) {
        if (!quake_mdl_reader_float(reader, &values[i])) {
            return 0;
        }
    }
    return 1;
}

/* Reads `count` bytes as they are into `bytes`. */
static int quake_mdl_reader_raw(
    QuakeMdlReader *reader, unsigned char *bytes, unsigned long count)
{

    const unsigned char *at = quake_mdl_reader_take(reader, count);

    if (at == NULL) {
        return 0;
    }
    memcpy(bytes, at, count);
    return 1;
}

/* Allocates `count` items of `size` bytes, set to zero, so that
   `quake_mdl_free` can free a part read only in part. Returns NULL
   without a fault when `count` is 0. The caller has checked that the
   items' bytes are in the file, so `count` times `size` cannot
   overflow. */
static void *quake_mdl_reader_allocate(
    QuakeMdlReader *reader, unsigned long count, size_t size)
{

    void *items;

    if (count == 0) {
        return NULL;
    }
    items = calloc((size_t)count, size);
    if (items == NULL) {
        quake_mdl_reader_fail(reader, "out of memory");
    }
    return items;
}

/* Refuses a count below 0, or one whose items, each at least
   `smallest` bytes long, would run past the end of the file. */
static int quake_mdl_reader_check_count(
    QuakeMdlReader *reader, long count, unsigned long smallest)
{
    if (count < 0) {
        return quake_mdl_reader_fail(reader, "a count is negative");
    }
    if ((unsigned long)count > quake_mdl_reader_left(reader) / smallest) {
        return quake_mdl_reader_fail(
            reader, "a part runs past the end of the file");
    }
    return 1;
}

/* Reads a packed vertex. */
static int quake_mdl_reader_packed_vertex(
    QuakeMdlReader *reader, QuakeMdlPackedVertex *vertex)
{

    unsigned char bytes[4];

    if (!quake_mdl_reader_raw(reader, bytes, 4)) {
        return 0;
    }
    vertex->position[0] = bytes[0];
    vertex->position[1] = bytes[1];
    vertex->position[2] = bytes[2];
    vertex->normal = bytes[3];
    return 1;
}

/* Reads the header, refusing a magic and version the reader does not
   cover, and any negative count or skin side. */
static int quake_mdl_reader_header(
    QuakeMdlReader *reader, QuakeMdlHeader *header)
{

    int idpo;

    if (!quake_mdl_reader_raw(reader, (unsigned char *)header->magic, 4)
        || !quake_mdl_reader_int32(reader, &header->version)) {
        return 0;
    }
    idpo = memcmp(header->magic, "IDPO", 4) == 0;
    if (!(idpo && (header->version == 6 || header->version == 3))
        && !(memcmp(header->magic, "RAPO", 4) == 0 && header->version == 50)) {
        reader->offset = 0;
        return quake_mdl_reader_fail(
            reader, "the magic and version are not ones the reader covers");
    }
    if (!quake_mdl_reader_floats(reader, header->scale, 3)
        || !quake_mdl_reader_floats(reader, header->origin, 3)
        || !quake_mdl_reader_float(reader, &header->bounding_radius)
        || !quake_mdl_reader_floats(reader, header->eye_position, 3)
        || !quake_mdl_reader_int32(reader, &header->skin_count)
        || !quake_mdl_reader_int32(reader, &header->skin_width)
        || !quake_mdl_reader_int32(reader, &header->skin_height)
        || !quake_mdl_reader_int32(reader, &header->vertex_count)
        || !quake_mdl_reader_int32(reader, &header->triangle_count)
        || !quake_mdl_reader_int32(reader, &header->frame_count)
        || !quake_mdl_reader_int32(reader, &header->sync_type)) {
        return 0;
    }
    if (header->version != 3
        && (!quake_mdl_reader_int32(reader, &header->flags)
            || !quake_mdl_reader_float(reader, &header->size))) {
        return 0;
    }
    if (header->version == 50) {
        if (!quake_mdl_reader_int32(
                reader, &header->texture_coordinate_count)) {
            return 0;
        }
    } else {
        header->texture_coordinate_count = header->vertex_count;
    }
    if (header->skin_count < 0 || header->skin_width < 0
        || header->skin_height < 0 || header->vertex_count < 0
        || header->triangle_count < 0 || header->frame_count < 0
        || header->texture_coordinate_count < 0) {
        return quake_mdl_reader_fail(
            reader, "a count or a skin side is negative");
    }
    return 1;
}

/* Reads a type, refusing one other than 0 and 1. */
static int quake_mdl_reader_type(QuakeMdlReader *reader, long *type)
{
    if (!quake_mdl_reader_int32(reader, type)) {
        return 0;
    }
    if (*type != QUAKE_MDL_TYPE_SINGLE && *type != QUAKE_MDL_TYPE_GROUP) {
        reader->offset -= 4;
        return quake_mdl_reader_fail(
            reader, "a skin or frame type is neither 0 nor 1");
    }
    return 1;
}

/* Reads `count` intervals into a new array. */
static int quake_mdl_reader_intervals(
    QuakeMdlReader *reader, float **intervals, long count)
{
    if (!quake_mdl_reader_check_count(reader, count, 4)) {
        return 0;
    }
    *intervals = (float *)quake_mdl_reader_allocate(
        reader, (unsigned long)count, sizeof **intervals);
    if (count > 0 && *intervals == NULL) {
        return 0;
    }
    return quake_mdl_reader_floats(reader, *intervals, (int)count);
}

/* Reads `count` pictures of `size` bytes each into one new array,
   refusing them when they run past the end without multiplying first,
   so that the length cannot overflow. */
static int quake_mdl_reader_pictures(
    QuakeMdlReader *reader,
    unsigned char **pictures,
    long count,
    unsigned long size)
{
    if (size != 0
        && (unsigned long)count > quake_mdl_reader_left(reader) / size) {
        return quake_mdl_reader_fail(
            reader, "a skin runs past the end of the file");
    }
    *pictures = (unsigned char *)quake_mdl_reader_allocate(
        reader, (unsigned long)count * size, 1);
    if (*pictures == NULL) {
        return (unsigned long)count * size == 0;
    }
    return quake_mdl_reader_raw(reader, *pictures, (unsigned long)count * size);
}

/* Reads the skins: single skins and skin groups. */
static int quake_mdl_reader_skins(QuakeMdlReader *reader, QuakeMdlFile *file)
{

    const QuakeMdlHeader *header = &file->header;
    unsigned long size;
    long i;

    if (!quake_mdl_reader_check_count(reader, header->skin_count, 4)) {
        return 0;
    }
    /* One picture must fit in what is left, which also keeps the
       picture's length from overflowing. A model with no skins may
       give any sides. */
    if (header->skin_count > 0 && header->skin_width != 0
        && (unsigned long)header->skin_height
            > quake_mdl_reader_left(reader)
                / (unsigned long)header->skin_width) {
        return quake_mdl_reader_fail(
            reader, "a skin runs past the end of the file");
    }
    size = (unsigned long)header->skin_width
        * (unsigned long)header->skin_height;
    file->skin_groups = (QuakeMdlSkinGroup *)quake_mdl_reader_allocate(
        reader, (unsigned long)header->skin_count, sizeof *file->skin_groups);
    if (header->skin_count > 0 && file->skin_groups == NULL) {
        return 0;
    }
    for (i = 0; i < header->skin_count; i++) {
        QuakeMdlSkinGroup *group = &file->skin_groups[i];
        if (!quake_mdl_reader_type(reader, &group->type)) {
            return 0;
        }
        if (group->type == QUAKE_MDL_TYPE_SINGLE) {
            group->picture_count = 1;
        } else if (!quake_mdl_reader_int32(reader, &group->picture_count)
            || !quake_mdl_reader_intervals(
                reader, &group->intervals, group->picture_count)) {
            return 0;
        }
        if (!quake_mdl_reader_pictures(
                reader, &group->pictures, group->picture_count, size)) {
            return 0;
        }
    }
    return 1;
}

/* Reads the texture coordinates. */
static int quake_mdl_reader_texture_coordinates(
    QuakeMdlReader *reader, QuakeMdlFile *file)
{

    long count = file->header.texture_coordinate_count;
    long i;

    if (!quake_mdl_reader_check_count(reader, count, 12)) {
        return 0;
    }
    file->texture_coordinates =
        (QuakeMdlTextureCoordinate *)quake_mdl_reader_allocate(
            reader, (unsigned long)count, sizeof *file->texture_coordinates);
    if (count > 0 && file->texture_coordinates == NULL) {
        return 0;
    }
    for (i = 0; i < count; i++) {
        QuakeMdlTextureCoordinate *coordinate = &file->texture_coordinates[i];
        if (!quake_mdl_reader_int32(reader, &coordinate->on_seam)
            || !quake_mdl_reader_int32(reader, &coordinate->s)
            || !quake_mdl_reader_int32(reader, &coordinate->t)) {
            return 0;
        }
    }
    return 1;
}

/* Reads the triangles, refusing a corner that names a vertex or a
   texture coordinate that does not exist. */
static int quake_mdl_reader_triangles(
    QuakeMdlReader *reader, QuakeMdlFile *file)
{

    const QuakeMdlHeader *header = &file->header;
    long i;
    int corner;

    if (!quake_mdl_reader_check_count(reader, header->triangle_count, 16)) {
        return 0;
    }
    file->triangles = (QuakeMdlTriangle *)quake_mdl_reader_allocate(
        reader, (unsigned long)header->triangle_count, sizeof *file->triangles);
    if (header->triangle_count > 0 && file->triangles == NULL) {
        return 0;
    }
    for (i = 0; i < header->triangle_count; i++) {
        QuakeMdlTriangle *triangle = &file->triangles[i];
        if (!quake_mdl_reader_int32(reader, &triangle->faces_front)) {
            return 0;
        }
        for (corner = 0; corner < 3; corner++) {
            int read = header->version == 50
                ? quake_mdl_reader_uint16(reader, &triangle->vertices[corner])
                : quake_mdl_reader_int32(reader, &triangle->vertices[corner]);
            if (!read) {
                return 0;
            }
        }
        for (corner = 0; corner < 3; corner++) {
            if (header->version != 50) {
                triangle->texture_coordinates[corner] =
                    triangle->vertices[corner];
            } else if (!quake_mdl_reader_uint16(
                           reader, &triangle->texture_coordinates[corner])) {
                return 0;
            }
        }
        for (corner = 0; corner < 3; corner++) {
            if (triangle->vertices[corner] < 0
                || triangle->vertices[corner] >= header->vertex_count
                || triangle->texture_coordinates[corner] < 0
                || triangle->texture_coordinates[corner]
                    >= header->texture_coordinate_count) {
                return quake_mdl_reader_fail(
                    reader,
                    "a triangle's corner names a vertex or texture "
                    "coordinate that does not exist");
            }
        }
    }
    return 1;
}

/* Reads one frame: its box, its name (none in version 3) and its
   vertices. */
static int quake_mdl_reader_frame(
    QuakeMdlReader *reader, const QuakeMdlHeader *header, QuakeMdlFrame *frame)
{

    long i;

    if (!quake_mdl_reader_packed_vertex(reader, &frame->minimum)
        || !quake_mdl_reader_packed_vertex(reader, &frame->maximum)) {
        return 0;
    }
    if (header->version != 3
        && !quake_mdl_reader_raw(reader, (unsigned char *)frame->name, 16)) {
        return 0;
    }
    if (!quake_mdl_reader_check_count(reader, header->vertex_count, 4)) {
        return 0;
    }
    frame->vertices = (QuakeMdlPackedVertex *)quake_mdl_reader_allocate(
        reader, (unsigned long)header->vertex_count, sizeof *frame->vertices);
    if (header->vertex_count > 0 && frame->vertices == NULL) {
        return 0;
    }
    for (i = 0; i < header->vertex_count; i++) {
        if (!quake_mdl_reader_packed_vertex(reader, &frame->vertices[i])) {
            return 0;
        }
    }
    return 1;
}

/* Reads the frames: single frames and frame groups. */
static int quake_mdl_reader_frames(QuakeMdlReader *reader, QuakeMdlFile *file)
{

    const QuakeMdlHeader *header = &file->header;
    unsigned long smallest = header->version == 3 ? 8 : 24;
    long i;
    long j;

    if (!quake_mdl_reader_check_count(reader, header->frame_count, 4)) {
        return 0;
    }
    file->frame_groups = (QuakeMdlFrameGroup *)quake_mdl_reader_allocate(
        reader, (unsigned long)header->frame_count, sizeof *file->frame_groups);
    if (header->frame_count > 0 && file->frame_groups == NULL) {
        return 0;
    }
    for (i = 0; i < header->frame_count; i++) {
        QuakeMdlFrameGroup *group = &file->frame_groups[i];
        if (!quake_mdl_reader_type(reader, &group->type)) {
            return 0;
        }
        if (group->type == QUAKE_MDL_TYPE_SINGLE) {
            group->frame_count = 1;
        } else if (!quake_mdl_reader_int32(reader, &group->frame_count)
            || !quake_mdl_reader_packed_vertex(reader, &group->minimum)
            || !quake_mdl_reader_packed_vertex(reader, &group->maximum)
            || !quake_mdl_reader_intervals(
                reader, &group->intervals, group->frame_count)) {
            return 0;
        }
        if (!quake_mdl_reader_check_count(
                reader, group->frame_count, smallest)) {
            return 0;
        }
        group->frames = (QuakeMdlFrame *)quake_mdl_reader_allocate(
            reader, (unsigned long)group->frame_count, sizeof *group->frames);
        if (group->frame_count > 0 && group->frames == NULL) {
            return 0;
        }
        for (j = 0; j < group->frame_count; j++) {
            if (!quake_mdl_reader_frame(reader, header, &group->frames[j])) {
                return 0;
            }
        }
    }
    return 1;
}

/* Reads the whole file in order, and keeps any bytes after the last
   frame. */
static int quake_mdl_reader_file(QuakeMdlReader *reader, QuakeMdlFile *file)
{

    unsigned long left;

    if (!quake_mdl_reader_header(reader, &file->header)
        || !quake_mdl_reader_skins(reader, file)
        || !quake_mdl_reader_texture_coordinates(reader, file)
        || !quake_mdl_reader_triangles(reader, file)
        || !quake_mdl_reader_frames(reader, file)) {
        return 0;
    }
    left = quake_mdl_reader_left(reader);
    file->trailing_length = left;
    file->trailing =
        (unsigned char *)quake_mdl_reader_allocate(reader, left, 1);
    if (left > 0 && file->trailing == NULL) {
        return 0;
    }
    return left == 0 || quake_mdl_reader_raw(reader, file->trailing, left);
}

QuakeMdlFile *quake_mdl_read(
    const unsigned char *bytes, unsigned long length, QuakeMdlProblem *problem)
{

    QuakeMdlReader reader;
    QuakeMdlFile *file;

    reader.bytes = bytes;
    reader.length = length;
    reader.offset = 0;
    reader.fault = NULL;
    reader.fault_offset = 0;
    file = (QuakeMdlFile *)calloc(1, sizeof *file);
    if (file == NULL) {
        quake_mdl_reader_fail(&reader, "out of memory");
    } else if (!quake_mdl_reader_file(&reader, file)) {
        quake_mdl_free(file);
        file = NULL;
    }
    if (file == NULL && problem != NULL) {
        problem->fault = reader.fault;
        problem->offset = reader.fault_offset;
    }
    return file;
}

void quake_mdl_free(QuakeMdlFile *file)
{

    long i;
    long j;

    if (file == NULL) {
        return;
    }
    if (file->skin_groups != NULL) {
        for (i = 0; i < file->header.skin_count; i++) {
            free(file->skin_groups[i].intervals);
            free(file->skin_groups[i].pictures);
        }
        free(file->skin_groups);
    }
    if (file->frame_groups != NULL) {
        for (i = 0; i < file->header.frame_count; i++) {
            QuakeMdlFrameGroup *group = &file->frame_groups[i];
            if (group->frames != NULL) {
                for (j = 0; j < group->frame_count; j++) {
                    free(group->frames[j].vertices);
                }
                free(group->frames);
            }
            free(group->intervals);
        }
        free(file->frame_groups);
    }
    free(file->texture_coordinates);
    free(file->triangles);
    free(file->trailing);
    free(file);
}

void quake_mdl_position(
    const QuakeMdlHeader *header,
    const QuakeMdlPackedVertex *vertex,
    float position[3])
{

    int axis;

    for (axis = 0; axis < 3; axis++) {
        position[axis] = header->origin[axis]
            + header->scale[axis] * (float)vertex->position[axis];
    }
}

#endif /* QUAKE_MDL_READER_IMPLEMENTATION */
