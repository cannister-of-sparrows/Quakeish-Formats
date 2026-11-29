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

/* rmf_reader.h: a reference reader for Worldcraft and Hammer `.rmf`
   maps.

   This header reads a whole `.rmf` file, already in memory, into plain
   structs. It covers versions 1.8, 2.2 and 3.7. It reads only; it has
   no writer. Every number in the file is little-endian, with no padding
   between fields. The structs hold the fields in the order the file
   holds them, and the reading functions show the type and size of each
   one.

   To use it, write

       #define RMF_READER_IMPLEMENTATION
       #include "rmf_reader.h"

   in exactly one C file. Every other file includes the header without
   the define, and gets only the declarations. Then call `rmf_read` with
   the file's bytes, look at the `RmfFile` it returns, and give it to
   `rmf_free` when done.

   Objects nest to any depth. The reader walks them with a stack of its
   own, kept with `malloc`, never by calling itself, so a deep file
   cannot run the program out of stack. `rmf_free` walks them the same
   way.

   The reader checks every count and length against the bytes left
   before it reads or allocates anything, and never reads past the end
   of the buffer. It refuses a file whose structure is damaged: a wrong
   magic or version, a count or length that runs past the end, a
   negative count, a short text with no bytes or not ended by its only
   zero, a fixed-length name with no zero, an object kind other than
   the four, a world anywhere but first, or bytes after the world that
   are not one whole camera block. It keeps the values of fields as
   they are, and does not refuse a value outside its usual range.

   It assumes 8-bit bytes, a 32-bit `unsigned int`, and floats in IEEE
   754 form, kept in the same byte order as integers. Numbers are
   decoded from the file byte by byte, so the host's byte order does not
   matter otherwise. Memory comes from `malloc` and goes back through
   `free`. The reader holds no state between calls, so separate calls
   may run on separate threads. */

#ifndef RMF_READER_H
#define RMF_READER_H

#include <stddef.h>

/* Three floats: a point or a direction. */
typedef struct RmfVector {
    float x;
    float y;
    float z;
} RmfVector;

/* A short text: a length byte, then that many bytes, which are the
   text and one zero. `length` is the length byte: the count of bytes,
   the ending zero among them. `bytes` holds those bytes, so it is a C
   string. */
typedef struct RmfShortText {
    unsigned char length;
    char *bytes;
} RmfShortText;

/* A key and its value, as entity data and path nodes hold them. */
typedef struct RmfSetting {
    RmfShortText key;
    RmfShortText value;
} RmfSetting;

/* The versions covered. */
typedef enum RmfVersion {
    RMF_VERSION_1_8,
    RMF_VERSION_2_2,
    RMF_VERSION_3_7
} RmfVersion;

/* The first 7 bytes of the file. `version` is the float the file holds,
   1.8, 2.2 or 3.7; `RmfFile.version` names it. */
typedef struct RmfHeader {
    float version;
    char magic[3];
} RmfHeader;

/* One visgroup. `name` is a fixed-length name: the text, a zero, and
   the leftover bytes after it, kept as the file holds them. `unknown`
   and `padding` are kept as the file holds them too. */
typedef struct RmfVisgroup {
    char name[128];
    unsigned char colour[3];
    unsigned char unknown;
    long id;
    unsigned char shown;
    unsigned char padding[3];
} RmfVisgroup;

/* A world's or an entity's class and settings. `unknown` is kept as
   the file holds it. */
typedef struct RmfEntityData {
    RmfShortText class_name;
    long angle;
    long spawnflags;
    long setting_count;
    RmfSetting *settings;
    unsigned char unknown[12];
} RmfEntityData;

/* A face's texture alignment. Version 1.8 holds only `rotation`, the
   shifts and the scales, in that order, and there the axes are zeros.
   Versions 2.2 and 3.7 hold every field, in the order of the struct. */
typedef struct RmfAlignment {
    RmfVector s_axis;
    float s_shift;
    RmfVector t_axis;
    float t_shift;
    float rotation;
    float s_scale;
    float t_scale;
} RmfAlignment;

/* One face of a solid. `texture` is a fixed-length name, kept whole,
   its last 4 bytes among them. `plane` is three points on the face's
   plane. */
typedef struct RmfFace {
    char texture[260];
    RmfAlignment alignment;
    long unknown_1;
    long unknown_2;
    long unknown_3;
    long unknown_4;
    long corner_count;
    RmfVector *corners;
    RmfVector plane[3];
} RmfFace;

/* One node of a path, with its settings. */
typedef struct RmfPathNode {
    RmfVector position;
    long id;
    char name[128];
    long setting_count;
    RmfSetting *settings;
} RmfPathNode;

/* One path, with its nodes. */
typedef struct RmfPath {
    char name[128];
    char class_name[128];
    long direction;
    long node_count;
    RmfPathNode *nodes;
} RmfPath;

/* The four kinds of object, which the file names with the short texts
   `CMapWorld`, `CMapGroup`, `CMapSolid` and `CMapEntity`. */
typedef enum RmfObjectKind {
    RMF_OBJECT_WORLD,
    RMF_OBJECT_GROUP,
    RMF_OBJECT_SOLID,
    RMF_OBJECT_ENTITY
} RmfObjectKind;

/* One object, with its children, and the fields its kind adds.

   Every object has `kind`, `visgroup_id`, `colour` and its children.
   The fields after those belong to one kind or two, as their comments
   say, and are zeros and NULL for the other kinds. */
typedef struct RmfObject {
    RmfObjectKind kind;
    long visgroup_id;
    unsigned char colour[3];
    long child_count;
    struct RmfObject *children;

    /* A world's or an entity's class and settings. */
    RmfEntityData entity_data;

    /* A world's paths. */
    long path_count;
    RmfPath *paths;

    /* A solid's faces. */
    long face_count;
    RmfFace *faces;

    /* An entity's flags, origin and unknown bytes, kept as the file
       holds them. */
    short flags;
    RmfVector origin;
    unsigned char unknown[4];
} RmfObject;

/* One camera. */
typedef struct RmfCamera {
    RmfVector eye;
    RmfVector look;
} RmfCamera;

/* The camera block, with its cameras. */
typedef struct RmfCameraBlock {
    char magic[8];
    float camera_version;
    long active_camera;
    long camera_count;
    RmfCamera *cameras;
} RmfCameraBlock;

/* A whole `.rmf` file. `world` is the first object, and holds every
   other object among its children. `has_camera_block` is 1 when the
   file ends with a camera block, and 0 when it ends after the world;
   `camera_block` is zeros then. Every pointer to an array is NULL when
   its count is 0. */
typedef struct RmfFile {
    RmfHeader header;
    RmfVersion version;
    long visgroup_count;
    RmfVisgroup *visgroups;
    RmfObject world;
    int has_camera_block;
    RmfCameraBlock camera_block;
} RmfFile;

/* Why a file was refused, and where. `fault` is a sentence in English,
   such as "a count runs past the end of the file". `offset` is where in
   the file the reader was when it refused it. */
typedef struct RmfProblem {
    const char *fault;
    unsigned long offset;
} RmfProblem;

/* Reads the `length` bytes at `bytes` as a `.rmf` file.

   Returns the file read, which the caller frees with `rmf_free`. The
   result keeps no pointer to `bytes`. Returns NULL when the file is
   refused or memory runs out, and then, when `problem` is not NULL,
   fills it in; "out of memory" is the fault when memory runs out. */
RmfFile *rmf_read(
    const unsigned char *bytes, unsigned long length, RmfProblem *problem);

/* Frees a file that `rmf_read` returned, and everything in it. Does
   nothing when `file` is NULL. */
void rmf_free(RmfFile *file);

#endif /* RMF_READER_H */

#ifdef RMF_READER_IMPLEMENTATION

#include <stdlib.h>
#include <string.h>

/* These fail to compile when a type has another size than the reader
   assumes (see the head comment). */
typedef char rmf_reader_unsigned_int_has_4_bytes[
    sizeof(unsigned int) == 4 ? 1 : -1];
typedef char rmf_reader_float_has_4_bytes[sizeof(float) == 4 ? 1 : -1];

/* Where the reader is in the file, and the first fault it found. */
typedef struct RmfReader {
    const unsigned char *bytes;
    unsigned long length;
    unsigned long offset;
    RmfVersion version;
    const char *fault;
    unsigned long fault_offset;
} RmfReader;

/* Records why the file is refused, keeping the first fault only.
   Always returns 0, so that a caller can write `return
   rmf_reader_fail(...)`. */
static int rmf_reader_fail(RmfReader *reader, const char *fault)
{
    if (reader->fault == NULL) {
        reader->fault = fault;
        reader->fault_offset = reader->offset;
    }
    return 0;
}

/* How many bytes are left after the reader's offset. */
static unsigned long rmf_reader_left(const RmfReader *reader)
{
    return reader->length - reader->offset;
}

/* Checks that `count` more bytes are there, and returns a pointer to
   them, moving the offset past them. Returns NULL, after recording the
   fault, when they run past the end. */
static const unsigned char *rmf_reader_take(
    RmfReader *reader, unsigned long count)
{

    const unsigned char *start;

    if (count > rmf_reader_left(reader)) {
        rmf_reader_fail(reader, "a field runs past the end of the file");
        return NULL;
    }
    start = reader->bytes + reader->offset;
    reader->offset += count;
    return start;
}

/* The 4 bytes at `bytes` as a little-endian unsigned number. */
static unsigned int rmf_reader_unsigned_from(const unsigned char *bytes)
{
    return (unsigned int)bytes[0]
        | ((unsigned int)bytes[1] << 8)
        | ((unsigned int)bytes[2] << 16)
        | ((unsigned int)bytes[3] << 24);
}

/* Reads `count` bytes as they are, such as unknown or padding bytes. */
static int rmf_reader_raw(
    RmfReader *reader, unsigned char *value, unsigned long count)
{

    const unsigned char *bytes = rmf_reader_take(reader, count);

    if (bytes == NULL) {
        return 0;
    }
    memcpy(value, bytes, count);
    return 1;
}

/* Reads an int16, two's complement. */
static int rmf_reader_int16(RmfReader *reader, short *value)
{

    unsigned int bits;
    const unsigned char *bytes = rmf_reader_take(reader, 2);

    if (bytes == NULL) {
        return 0;
    }
    bits = (unsigned int)bytes[0] | ((unsigned int)bytes[1] << 8);
    if (bits >= 0x8000u) {
        *value = (short)((long)bits - 65536L);
    } else {
        *value = (short)bits;
    }
    return 1;
}

/* Reads an int32, two's complement. */
static int rmf_reader_int32(RmfReader *reader, long *value)
{

    unsigned long bits;
    const unsigned char *bytes = rmf_reader_take(reader, 4);

    if (bytes == NULL) {
        return 0;
    }
    bits = (unsigned long)rmf_reader_unsigned_from(bytes);
    if (bits >= 0x80000000UL) {
        *value = (long)(bits - 0x80000000UL) - 2147483647L - 1L;
    } else {
        *value = (long)bits;
    }
    return 1;
}

/* Reads a float. Its bits are copied into a `float` as they are, so
   this assumes IEEE 754 single precision. */
static int rmf_reader_float(RmfReader *reader, float *value)
{

    unsigned int bits;
    const unsigned char *bytes = rmf_reader_take(reader, 4);

    if (bytes == NULL) {
        return 0;
    }
    bits = rmf_reader_unsigned_from(bytes);
    memcpy(value, &bits, sizeof *value);
    return 1;
}

/* Reads a vector. */
static int rmf_reader_vector(RmfReader *reader, RmfVector *value)
{
    return rmf_reader_float(reader, &value->x)
        && rmf_reader_float(reader, &value->y)
        && rmf_reader_float(reader, &value->z);
}

/* Reads a short text: a length byte, then that many bytes, which must
   be the text and then one zero, with no other zero. The text before
   the zero may be empty, and then the length byte is 1. */
static int rmf_reader_short_text(RmfReader *reader, RmfShortText *text)
{

    unsigned char length;
    const unsigned char *bytes;

    if (!rmf_reader_raw(reader, &length, 1)) {
        return 0;
    }
    if (length == 0) {
        return rmf_reader_fail(reader, "a short text has no bytes");
    }
    bytes = rmf_reader_take(reader, length);
    if (bytes == NULL) {
        return 0;
    }
    if (bytes[length - 1] != 0
        || memchr(bytes, 0, (size_t)length - 1) != NULL) {
        return rmf_reader_fail(
            reader, "a short text is not ended by its only zero byte");
    }
    text->bytes = (char *)malloc(length);
    if (text->bytes == NULL) {
        return rmf_reader_fail(reader, "out of memory");
    }
    memcpy(text->bytes, bytes, length);
    text->length = length;
    return 1;
}

/* Reads a fixed-length name of `length` bytes, which must hold a zero. */
static int rmf_reader_name(RmfReader *reader, char *name, unsigned long length)
{

    const unsigned char *bytes = rmf_reader_take(reader, length);

    if (bytes == NULL) {
        return 0;
    }
    if (memchr(bytes, 0, length) == NULL) {
        return rmf_reader_fail(reader, "a fixed-length name has no zero byte");
    }
    memcpy(name, bytes, length);
    return 1;
}

/* Reads a count, refusing a negative one, and one whose items, each
   at least `item_length` bytes long, would run past the end. */
static int rmf_reader_count(
    RmfReader *reader, long *count, unsigned long item_length)
{
    if (!rmf_reader_int32(reader, count)) {
        return 0;
    }
    if (*count < 0) {
        return rmf_reader_fail(reader, "a count is negative");
    }
    if ((unsigned long)*count > rmf_reader_left(reader) / item_length) {
        return rmf_reader_fail(reader, "a count runs past the end of the file");
    }
    return 1;
}

/* Allocates `count` items of `size` bytes each, set to zero, so that
   `rmf_free` can free a part read only in part. Returns NULL for a
   count of 0, and NULL after recording the fault when memory runs out;
   the caller tells the two apart by `reader->fault`. */
static void *rmf_reader_allocate(RmfReader *reader, long count, size_t size)
{

    void *items;

    if (count == 0) {
        return NULL;
    }
    items = calloc((size_t)count, size);
    if (items == NULL) {
        rmf_reader_fail(reader, "out of memory");
    }
    return items;
}

/* The smallest number of bytes each kind of item takes in the file,
   used to check counts before allocating. A short text takes at least
   2 bytes: its length and the zero. */
static const unsigned long rmf_reader_visgroup_length = 140;
static const unsigned long rmf_reader_setting_least = 2 + 2;
static const unsigned long rmf_reader_object_least = 2 + 11;
static const unsigned long rmf_reader_path_least = 264;
static const unsigned long rmf_reader_node_least = 148;
static const unsigned long rmf_reader_corner_length = 12;
static const unsigned long rmf_reader_camera_length = 24;

/* The length of a face's alignment in the version being read. */
static unsigned long rmf_reader_alignment_length(const RmfReader *reader)
{
    return reader->version == RMF_VERSION_1_8 ? 20 : 44;
}

/* Reads a count of settings and the settings into a new array. */
static int rmf_reader_settings(
    RmfReader *reader, long *count, RmfSetting **settings)
{

    long i;

    if (!rmf_reader_count(reader, count, rmf_reader_setting_least)) {
        return 0;
    }
    *settings = (RmfSetting *)rmf_reader_allocate(
        reader, *count, sizeof **settings);
    if (reader->fault != NULL) {
        return 0;
    }
    for (i = 0; i < *count; i++) {
        if (!rmf_reader_short_text(reader, &(*settings)[i].key)
            || !rmf_reader_short_text(reader, &(*settings)[i].value)) {
            return 0;
        }
    }
    return 1;
}

/* Reads the header, refusing a version whose bits are not exactly
   those of 1.8, 2.2 or 3.7, or a wrong magic. */
static int rmf_reader_header(RmfReader *reader, RmfHeader *header)
{

    unsigned int bits;
    const unsigned char *bytes = rmf_reader_take(reader, 4);

    if (bytes == NULL) {
        return 0;
    }
    bits = rmf_reader_unsigned_from(bytes);
    if (bits == 0x3FE66666u) {
        reader->version = RMF_VERSION_1_8;
    } else if (bits == 0x400CCCCDu) {
        reader->version = RMF_VERSION_2_2;
    } else if (bits == 0x406CCCCDu) {
        reader->version = RMF_VERSION_3_7;
    } else {
        return rmf_reader_fail(reader, "the version is not one covered");
    }
    memcpy(&header->version, &bits, sizeof header->version);
    if (!rmf_reader_raw(reader, (unsigned char *)header->magic, 3)) {
        return 0;
    }
    if (memcmp(header->magic, "RMF", 3) != 0) {
        return rmf_reader_fail(reader, "the magic is not RMF");
    }
    return 1;
}

/* Reads the visgroups. */
static int rmf_reader_visgroups(RmfReader *reader, RmfFile *file)
{

    long i;
    RmfVisgroup *visgroup;

    if (!rmf_reader_count(
            reader, &file->visgroup_count, rmf_reader_visgroup_length)) {
        return 0;
    }
    file->visgroups = (RmfVisgroup *)rmf_reader_allocate(
        reader, file->visgroup_count, sizeof *file->visgroups);
    if (reader->fault != NULL) {
        return 0;
    }
    for (i = 0; i < file->visgroup_count; i++) {
        visgroup = &file->visgroups[i];
        if (!rmf_reader_name(reader, visgroup->name, 128)
            || !rmf_reader_raw(reader, visgroup->colour, 3)
            || !rmf_reader_raw(reader, &visgroup->unknown, 1)
            || !rmf_reader_int32(reader, &visgroup->id)
            || !rmf_reader_raw(reader, &visgroup->shown, 1)
            || !rmf_reader_raw(reader, visgroup->padding, 3)) {
            return 0;
        }
    }
    return 1;
}

/* Reads entity data. */
static int rmf_reader_entity_data(RmfReader *reader, RmfEntityData *data)
{
    return rmf_reader_short_text(reader, &data->class_name)
        && rmf_reader_int32(reader, &data->angle)
        && rmf_reader_int32(reader, &data->spawnflags)
        && rmf_reader_settings(reader, &data->setting_count, &data->settings)
        && rmf_reader_raw(reader, data->unknown, 12);
}

/* Reads one path node and its settings. */
static int rmf_reader_path_node(RmfReader *reader, RmfPathNode *node)
{
    return rmf_reader_vector(reader, &node->position)
        && rmf_reader_int32(reader, &node->id)
        && rmf_reader_name(reader, node->name, 128)
        && rmf_reader_settings(reader, &node->setting_count, &node->settings);
}

/* Reads a world's paths and their nodes. */
static int rmf_reader_paths(RmfReader *reader, RmfObject *world)
{

    long i;
    long j;
    RmfPath *path;

    if (!rmf_reader_count(reader, &world->path_count, rmf_reader_path_least)) {
        return 0;
    }
    world->paths = (RmfPath *)rmf_reader_allocate(
        reader, world->path_count, sizeof *world->paths);
    if (reader->fault != NULL) {
        return 0;
    }
    for (i = 0; i < world->path_count; i++) {
        path = &world->paths[i];
        if (!rmf_reader_name(reader, path->name, 128)
            || !rmf_reader_name(reader, path->class_name, 128)
            || !rmf_reader_int32(reader, &path->direction)
            || !rmf_reader_count(
                reader, &path->node_count, rmf_reader_node_least)) {
            return 0;
        }
        path->nodes = (RmfPathNode *)rmf_reader_allocate(
            reader, path->node_count, sizeof *path->nodes);
        if (reader->fault != NULL) {
            return 0;
        }
        for (j = 0; j < path->node_count; j++) {
            if (!rmf_reader_path_node(reader, &path->nodes[j])) {
                return 0;
            }
        }
    }
    return 1;
}

/* Reads a face's alignment: 5 floats in version 1.8, 11 after it. */
static int rmf_reader_alignment(RmfReader *reader, RmfAlignment *alignment)
{
    if (reader->version == RMF_VERSION_1_8) {
        return rmf_reader_float(reader, &alignment->rotation)
            && rmf_reader_float(reader, &alignment->s_shift)
            && rmf_reader_float(reader, &alignment->t_shift)
            && rmf_reader_float(reader, &alignment->s_scale)
            && rmf_reader_float(reader, &alignment->t_scale);
    }
    return rmf_reader_vector(reader, &alignment->s_axis)
        && rmf_reader_float(reader, &alignment->s_shift)
        && rmf_reader_vector(reader, &alignment->t_axis)
        && rmf_reader_float(reader, &alignment->t_shift)
        && rmf_reader_float(reader, &alignment->rotation)
        && rmf_reader_float(reader, &alignment->s_scale)
        && rmf_reader_float(reader, &alignment->t_scale);
}

/* Reads one face, its corners and its plane. */
static int rmf_reader_face(RmfReader *reader, RmfFace *face)
{

    long i;

    if (!rmf_reader_name(reader, face->texture, 260)
        || !rmf_reader_alignment(reader, &face->alignment)
        || !rmf_reader_int32(reader, &face->unknown_1)
        || !rmf_reader_int32(reader, &face->unknown_2)
        || !rmf_reader_int32(reader, &face->unknown_3)
        || !rmf_reader_int32(reader, &face->unknown_4)
        || !rmf_reader_count(
            reader, &face->corner_count, rmf_reader_corner_length)) {
        return 0;
    }
    face->corners = (RmfVector *)rmf_reader_allocate(
        reader, face->corner_count, sizeof *face->corners);
    if (reader->fault != NULL) {
        return 0;
    }
    for (i = 0; i < face->corner_count; i++) {
        if (!rmf_reader_vector(reader, &face->corners[i])) {
            return 0;
        }
    }
    return rmf_reader_vector(reader, &face->plane[0])
        && rmf_reader_vector(reader, &face->plane[1])
        && rmf_reader_vector(reader, &face->plane[2]);
}

/* Reads a solid's faces. */
static int rmf_reader_faces(RmfReader *reader, RmfObject *solid)
{

    long i;
    unsigned long face_least = 260 + rmf_reader_alignment_length(reader)
        + 20 + 36;

    if (!rmf_reader_count(reader, &solid->face_count, face_least)) {
        return 0;
    }
    solid->faces = (RmfFace *)rmf_reader_allocate(
        reader, solid->face_count, sizeof *solid->faces);
    if (reader->fault != NULL) {
        return 0;
    }
    for (i = 0; i < solid->face_count; i++) {
        if (!rmf_reader_face(reader, &solid->faces[i])) {
            return 0;
        }
    }
    return 1;
}

/* Returns 1 when the `length` bytes at `bytes`, a short text's bytes,
   are `name` and its ending zero. */
static int rmf_reader_kind_is(
    const unsigned char *bytes, unsigned char length, const char *name)
{
    return (size_t)length == strlen(name) + 1
        && memcmp(bytes, name, length) == 0;
}

/* Reads what an object has before its children: its kind, visgroup
   id, colour and count of children, and allocates its children. The
   kind is a short text, compared in place with the four names. Only
   the first object may be a world, and it must be one. */
static int rmf_reader_object_start(
    RmfReader *reader, RmfObject *object, int is_first)
{

    unsigned char length;
    const unsigned char *kind;

    if (!rmf_reader_raw(reader, &length, 1)) {
        return 0;
    }
    kind = rmf_reader_take(reader, length);
    if (kind == NULL) {
        return 0;
    }
    if (rmf_reader_kind_is(kind, length, "CMapWorld")) {
        object->kind = RMF_OBJECT_WORLD;
    } else if (rmf_reader_kind_is(kind, length, "CMapGroup")) {
        object->kind = RMF_OBJECT_GROUP;
    } else if (rmf_reader_kind_is(kind, length, "CMapSolid")) {
        object->kind = RMF_OBJECT_SOLID;
    } else if (rmf_reader_kind_is(kind, length, "CMapEntity")) {
        object->kind = RMF_OBJECT_ENTITY;
    } else {
        return rmf_reader_fail(reader, "an object's kind is not one known");
    }
    if (is_first && object->kind != RMF_OBJECT_WORLD) {
        return rmf_reader_fail(reader, "the first object is not a world");
    }
    if (!is_first && object->kind == RMF_OBJECT_WORLD) {
        return rmf_reader_fail(reader, "a world is not the first object");
    }
    if (!rmf_reader_int32(reader, &object->visgroup_id)
        || !rmf_reader_raw(reader, object->colour, 3)
        || !rmf_reader_count(
            reader, &object->child_count, rmf_reader_object_least)) {
        return 0;
    }
    object->children = (RmfObject *)rmf_reader_allocate(
        reader, object->child_count, sizeof *object->children);
    return reader->fault == NULL;
}

/* Reads the fields an object's kind adds, after its last child. */
static int rmf_reader_object_end(RmfReader *reader, RmfObject *object)
{
    switch (object->kind) {
    case RMF_OBJECT_WORLD:
        return rmf_reader_entity_data(reader, &object->entity_data)
            && rmf_reader_paths(reader, object);
    case RMF_OBJECT_GROUP:
        return 1;
    case RMF_OBJECT_SOLID:
        return rmf_reader_faces(reader, object);
    case RMF_OBJECT_ENTITY:
        return rmf_reader_entity_data(reader, &object->entity_data)
            && rmf_reader_int16(reader, &object->flags)
            && rmf_reader_vector(reader, &object->origin)
            && rmf_reader_raw(reader, object->unknown, 4);
    }
    return rmf_reader_fail(reader, "an object's kind is not one known");
}

/* One object on the stack of objects being read or freed, with the
   index of the next child to visit. */
typedef struct RmfReaderFrame {
    RmfObject *object;
    long next_child;
} RmfReaderFrame;

/* A stack of frames that grows, doubling its room, as needed. */
typedef struct RmfReaderStack {
    RmfReaderFrame *frames;
    long count;
    long room;
} RmfReaderStack;

/* Pushes an object onto the stack. Returns 0 when memory runs out. */
static int rmf_reader_push(RmfReaderStack *stack, RmfObject *object)
{

    RmfReaderFrame *larger;
    long room;

    if (stack->count == stack->room) {
        room = stack->room == 0 ? 16 : stack->room * 2;
        larger = (RmfReaderFrame *)realloc(
            stack->frames, (size_t)room * sizeof *larger);
        if (larger == NULL) {
            return 0;
        }
        stack->frames = larger;
        stack->room = room;
    }
    stack->frames[stack->count].object = object;
    stack->frames[stack->count].next_child = 0;
    stack->count++;
    return 1;
}

/* Reads the world and every object inside it, depth first, in the
   order the file holds them. The object on top of the stack is the one
   whose children are being read; when it has none left, the fields its
   kind adds come next, and it is taken off the stack. */
static int rmf_reader_objects(RmfReader *reader, RmfObject *world)
{

    RmfReaderStack stack;
    RmfReaderFrame *top;
    RmfObject *child;
    int read = 1;

    stack.frames = NULL;
    stack.count = 0;
    stack.room = 0;
    if (!rmf_reader_object_start(reader, world, 1)) {
        return 0;
    }
    if (!rmf_reader_push(&stack, world)) {
        return rmf_reader_fail(reader, "out of memory");
    }
    while (stack.count != 0) {
        top = &stack.frames[stack.count - 1];
        if (top->next_child < top->object->child_count) {
            child = &top->object->children[top->next_child];
            top->next_child++;
            if (!rmf_reader_object_start(reader, child, 0)) {
                read = 0;
                break;
            }
            if (!rmf_reader_push(&stack, child)) {
                read = rmf_reader_fail(reader, "out of memory");
                break;
            }
        } else {
            if (!rmf_reader_object_end(reader, top->object)) {
                read = 0;
                break;
            }
            stack.count--;
        }
    }
    free(stack.frames);
    return read;
}

/* Reads the camera block, which must end the file. */
static int rmf_reader_camera_block(RmfReader *reader, RmfCameraBlock *block)
{

    long i;

    if (!rmf_reader_raw(reader, (unsigned char *)block->magic, 8)) {
        return 0;
    }
    if (memcmp(block->magic, "DOCINFO", 8) != 0) {
        return rmf_reader_fail(
            reader, "the bytes after the world are not a camera block");
    }
    if (!rmf_reader_float(reader, &block->camera_version)
        || !rmf_reader_int32(reader, &block->active_camera)
        || !rmf_reader_count(
            reader, &block->camera_count, rmf_reader_camera_length)) {
        return 0;
    }
    block->cameras = (RmfCamera *)rmf_reader_allocate(
        reader, block->camera_count, sizeof *block->cameras);
    if (reader->fault != NULL) {
        return 0;
    }
    for (i = 0; i < block->camera_count; i++) {
        if (!rmf_reader_vector(reader, &block->cameras[i].eye)
            || !rmf_reader_vector(reader, &block->cameras[i].look)) {
            return 0;
        }
    }
    if (rmf_reader_left(reader) != 0) {
        return rmf_reader_fail(reader, "bytes are left after the camera block");
    }
    return 1;
}

/* Reads every part of the file in order. */
static int rmf_reader_file(RmfReader *reader, RmfFile *file)
{
    if (!rmf_reader_header(reader, &file->header)) {
        return 0;
    }
    file->version = reader->version;
    if (!rmf_reader_visgroups(reader, file)
        || !rmf_reader_objects(reader, &file->world)) {
        return 0;
    }
    if (rmf_reader_left(reader) == 0) {
        return 1;
    }
    file->has_camera_block = 1;
    return rmf_reader_camera_block(reader, &file->camera_block);
}

RmfFile *rmf_read(
    const unsigned char *bytes, unsigned long length, RmfProblem *problem)
{

    RmfReader reader;
    RmfFile *file;

    reader.bytes = bytes;
    reader.length = length;
    reader.offset = 0;
    reader.version = RMF_VERSION_1_8;
    reader.fault = NULL;
    reader.fault_offset = 0;
    file = (RmfFile *)calloc(1, sizeof *file);
    if (file == NULL) {
        rmf_reader_fail(&reader, "out of memory");
    } else if (!rmf_reader_file(&reader, file)) {
        rmf_free(file);
        file = NULL;
    }
    if (file == NULL && problem != NULL) {
        problem->fault = reader.fault;
        problem->offset = reader.fault_offset;
    }
    return file;
}

/* Frees an array of settings and their texts. */
static void rmf_reader_free_settings(RmfSetting *settings, long count)
{

    long i;

    if (settings == NULL) {
        return;
    }
    for (i = 0; i < count; i++) {
        free(settings[i].key.bytes);
        free(settings[i].value.bytes);
    }
    free(settings);
}

/* Frees what one object holds, but not its children, and sets the
   pointers to NULL so that freeing it again does nothing. A part read
   only in part holds zeros, or NULL pointers, where reading stopped. */
static void rmf_reader_free_object_fields(RmfObject *object)
{

    long i;
    long j;
    RmfPath *path;

    free(object->entity_data.class_name.bytes);
    rmf_reader_free_settings(
        object->entity_data.settings, object->entity_data.setting_count);
    if (object->paths != NULL) {
        for (i = 0; i < object->path_count; i++) {
            path = &object->paths[i];
            if (path->nodes != NULL) {
                for (j = 0; j < path->node_count; j++) {
                    rmf_reader_free_settings(
                        path->nodes[j].settings, path->nodes[j].setting_count);
                }
                free(path->nodes);
            }
        }
        free(object->paths);
    }
    if (object->faces != NULL) {
        for (i = 0; i < object->face_count; i++) {
            free(object->faces[i].corners);
        }
        free(object->faces);
    }
    object->entity_data.class_name.bytes = NULL;
    object->entity_data.settings = NULL;
    object->entity_data.setting_count = 0;
    object->paths = NULL;
    object->path_count = 0;
    object->faces = NULL;
    object->face_count = 0;
}

/* Frees an object and every object inside it without taking memory,
   for when memory for a stack runs out. Each pass goes down from `top`
   to an object none of whose children have children of their own, and
   frees those children. It is slow on deep files, so it is used only
   as a fallback. */
static void rmf_reader_free_objects_slowly(RmfObject *top)
{

    RmfObject *object;
    long i;

    while (top->children != NULL) {
        object = top;
        for (;;) {
            for (i = 0; i < object->child_count; i++) {
                if (object->children[i].children != NULL) {
                    break;
                }
            }
            if (i == object->child_count) {
                break;
            }
            object = &object->children[i];
        }
        for (i = 0; i < object->child_count; i++) {
            rmf_reader_free_object_fields(&object->children[i]);
        }
        free(object->children);
        object->children = NULL;
        object->child_count = 0;
    }
    rmf_reader_free_object_fields(top);
}

/* Frees the world and every object inside it, with a stack as
   `rmf_reader_objects` reads them. An object's array of children is
   freed once every child in it has been freed. When memory for the
   stack runs out, the object on top is freed, with everything inside
   it, the slow way, and the walk goes on. */
static void rmf_reader_free_objects(RmfObject *world)
{

    RmfReaderStack stack;
    RmfReaderFrame *top;
    RmfObject *object;

    stack.frames = NULL;
    stack.count = 0;
    stack.room = 0;
    if (!rmf_reader_push(&stack, world)) {
        rmf_reader_free_objects_slowly(world);
        return;
    }
    while (stack.count != 0) {
        top = &stack.frames[stack.count - 1];
        object = top->object;
        if (object->children != NULL && top->next_child < object->child_count) {
            top->next_child++;
            if (!rmf_reader_push(
                    &stack, &object->children[top->next_child - 1])) {
                rmf_reader_free_objects_slowly(object);
            }
        } else {
            rmf_reader_free_object_fields(object);
            free(object->children);
            object->children = NULL;
            object->child_count = 0;
            stack.count--;
        }
    }
    free(stack.frames);
}

void rmf_free(RmfFile *file)
{
    if (file == NULL) {
        return;
    }
    free(file->visgroups);
    rmf_reader_free_objects(&file->world);
    free(file->camera_block.cameras);
    free(file);
}

#endif /* RMF_READER_IMPLEMENTATION */
