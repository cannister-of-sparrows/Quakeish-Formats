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

/* jmf_reader.h: a reference reader for J.A.C.K. `.jmf` maps.

   This header reads a whole `.jmf` file, already in memory, into plain
   structs. It covers versions 112, 115, 119, 121 and 122. It reads
   only; it has no writer. Every number in the file is little-endian,
   with no padding between fields. The structs hold the fields in the
   order the file holds them, and the reading functions show the type
   and size of each one.

   To use it, write

       #define JMF_READER_IMPLEMENTATION
       #include "jmf_reader.h"

   in exactly one C file. Every other file includes the header without
   the define, and gets only the declarations. Then call `jmf_read` with
   the file's bytes, look at the `JmfFile` it returns, and give it to
   `jmf_free` when done.

   The reader checks every count and length against the bytes left
   before it reads or allocates anything, and never reads past the end
   of the buffer. It refuses a file whose structure is damaged: a wrong
   magic or version, a count or length that runs past the end, a
   negative count, a text with a zero byte or a negative length other
   than -1, a texture name with no zero, a patch count above 1, or bytes
   left over that are not a whole entity. It keeps the values of fields
   as they are, and does not refuse a value outside its usual range.

   It assumes 8-bit bytes, a 32-bit `unsigned int`, and floats and
   doubles in IEEE 754 form, kept in the same byte order as integers.
   Numbers are decoded from the file byte by byte, so the host's byte
   order does not matter otherwise. Memory comes from `malloc` and goes
   back through `free`. The reader holds no state between calls, so
   separate calls may run on separate threads. */

#ifndef JMF_READER_H
#define JMF_READER_H

#include <stddef.h>

/* Three floats: a point or a direction. */
typedef struct JmfVector {
    float x;
    float y;
    float z;
} JmfVector;

/* A colour in the editor, as four bytes. */
typedef struct JmfColour {
    unsigned char red;
    unsigned char green;
    unsigned char blue;
    unsigned char alpha;
} JmfColour;

/* A text: an int32 length, then that many bytes, with no zero among
   them and none after them. `length` is the count of bytes, or -1 when
   the text is absent; then no bytes follow it.
   `bytes` holds the text and then one zero byte the reader adds, so it
   can be used as a C string; it is NULL when the text is absent. */
typedef struct JmfText {
    long length;
    char *bytes;
} JmfText;

/* A key and its value, as entities and path nodes hold them. */
typedef struct JmfSetting {
    JmfText key;
    JmfText value;
} JmfSetting;

/* The first 8 bytes of the file. */
typedef struct JmfHeader {
    char magic[4];
    long version;
} JmfHeader;

/* One background picture (version 122 only). `padding` is kept as the
   file holds it. */
typedef struct JmfBackgroundPicture {
    JmfText path;
    double scale;
    long luminance;
    long filtering;
    long invert;
    long offset_x;
    long offset_y;
    unsigned char padding[4];
} JmfBackgroundPicture;

/* One group. */
typedef struct JmfGroup {
    long id;
    long parent_id;
    long flags;
    long object_count;
    JmfColour colour;
} JmfGroup;

/* One visgroup. */
typedef struct JmfVisgroup {
    JmfText name;
    long id;
    JmfColour colour;
    unsigned char visible;
} JmfVisgroup;

/* The cordon box. */
typedef struct JmfCordon {
    JmfVector low;
    JmfVector high;
} JmfCordon;

/* One camera. */
typedef struct JmfCamera {
    JmfVector eye;
    JmfVector look;
    long flags;
    JmfColour colour;
} JmfCamera;

/* One node of a path, with its settings. */
typedef struct JmfPathNode {
    JmfText name;
    JmfText pass_target;
    JmfVector position;
    JmfVector angles;
    long flags;
    JmfColour colour;
    long setting_count;
    JmfSetting *settings;
} JmfPathNode;

/* One path, with its nodes. */
typedef struct JmfPath {
    JmfText class_name;
    JmfText name;
    long direction;
    long flags;
    JmfColour colour;
    long node_count;
    JmfPathNode *nodes;
} JmfPath;

/* How a texture lies on a face or a patch. `surface_flags` is in
   versions 119 and later, and 0 before them. `texture` is 64 bytes: the
   name, a zero, and the leftover bytes after it, kept as the file holds
   them. */
typedef struct JmfSurface {
    JmfVector u_axis;
    float u_shift;
    JmfVector v_axis;
    float v_shift;
    float u_scale;
    float v_scale;
    float rotation;
    long alignment;
    long value;
    long unknown;
    long contents;
    long surface_flags;
    char texture[64];
} JmfSurface;

/* One corner of a face. */
typedef struct JmfCorner {
    JmfVector point;
    float u;
    float v;
    long selection;
} JmfCorner;

/* One face of a solid, with its corners. */
typedef struct JmfFace {
    long flags;
    long corner_count;
    JmfSurface surface;
    JmfVector normal;
    float distance;
    long axis;
    JmfCorner *corners;
} JmfFace;

/* One point of a patch's grid. */
typedef struct JmfPatchPoint {
    JmfVector position;
    JmfVector normal;
    float u;
    float v;
    long selection;
} JmfPatchPoint;

/* One patch (versions 119 and later). `points` is the whole 32 by 32
   grid; point k is at (k / 32, k mod 32). */
typedef struct JmfPatch {
    long width;
    long height;
    JmfSurface surface;
    unsigned char unknown[4];
    JmfPatchPoint points[1024];
} JmfPatch;

/* One solid, with its faces and patches. In versions 119 and later the
   first 4 bytes are `patch_count`, and `unknown` is zeros; in 112 and
   115 they are `unknown`, kept as the file holds them, and
   `patch_count` is 0. */
typedef struct JmfSolid {
    long patch_count;
    unsigned char unknown[4];
    long flags;
    long group_id;
    long root_group_id;
    JmfColour colour;
    long visgroup_id_count;
    long *visgroup_ids;
    long face_count;
    JmfFace *faces;
    JmfPatch *patches;
} JmfSolid;

/* One entity, with its settings and solids.

   `special_keys` holds `special_key_count` texts: 1 in version 112, 4
   in 115, 12 in 119 and 13 in 121 and 122. The slots after those are
   absent texts.

   The fields from `spawnflags` to `unknown` are the entity's state.
   `radius` and `unknown` are in versions 115 and later; in 112 they
   are zeros. */
typedef struct JmfEntity {
    JmfText class_name;
    JmfVector origin;
    long flags;
    long group_id;
    long root_group_id;
    JmfColour colour;

    long special_key_count;
    JmfText special_keys[13];

    long spawnflags;
    JmfVector angles;
    long rendering;
    JmfColour render_colour;
    long render_mode;
    long render_effect;
    short body;
    short skin;
    long sequence;
    float frame_rate;
    float scale;
    float radius;
    unsigned char unknown[28];

    long setting_count;
    JmfSetting *settings;
    long visgroup_id_count;
    long *visgroup_ids;
    long solid_count;
    JmfSolid *solids;
} JmfEntity;

/* A whole `.jmf` file.

   `export_paths` is empty in version 112. `background_pictures` holds
   three pictures in version 122, and absent paths and zeros before it.
   `entity_count` is how many entities the file holds; the file stores
   no such count. Every pointer to an array is NULL when its count is
   0. */
typedef struct JmfFile {
    JmfHeader header;
    long export_path_count;
    JmfText *export_paths;
    JmfBackgroundPicture background_pictures[3];
    long group_count;
    JmfGroup *groups;
    long visgroup_count;
    JmfVisgroup *visgroups;
    JmfCordon cordon;
    long camera_count;
    JmfCamera *cameras;
    long path_count;
    JmfPath *paths;
    long entity_count;
    JmfEntity *entities;
} JmfFile;

/* Why a file was refused, and where. `fault` is a sentence in English,
   such as "a count runs past the end of the file". `offset` is where in
   the file the reader was when it refused it. */
typedef struct JmfProblem {
    const char *fault;
    unsigned long offset;
} JmfProblem;

/* Reads the `length` bytes at `bytes` as a `.jmf` file.

   Returns the file read, which the caller frees with `jmf_free`. The
   result keeps no pointer to `bytes`. Returns NULL when the file is
   refused or memory runs out, and then, when `problem` is not NULL,
   fills it in; "out of memory" is the fault when memory runs out. */
JmfFile *jmf_read(
    const unsigned char *bytes, unsigned long length, JmfProblem *problem);

/* Frees a file that `jmf_read` returned, and everything in it. Does
   nothing when `file` is NULL. */
void jmf_free(JmfFile *file);

#endif /* JMF_READER_H */

#ifdef JMF_READER_IMPLEMENTATION

#include <stdlib.h>
#include <string.h>

/* These fail to compile when a type has another size than the reader
   assumes (see the head comment). */
typedef char jmf_reader_unsigned_int_has_4_bytes[
    sizeof(unsigned int) == 4 ? 1 : -1];
typedef char jmf_reader_float_has_4_bytes[sizeof(float) == 4 ? 1 : -1];
typedef char jmf_reader_double_has_8_bytes[sizeof(double) == 8 ? 1 : -1];

/* Where the reader is in the file, and the first fault it found. */
typedef struct JmfReader {
    const unsigned char *bytes;
    unsigned long length;
    unsigned long offset;
    long version;
    const char *fault;
    unsigned long fault_offset;
} JmfReader;

/* Records why the file is refused, keeping the first fault only.
   Always returns 0, so that a caller can write `return
   jmf_reader_fail(...)`. */
static int jmf_reader_fail(JmfReader *reader, const char *fault)
{
    if (reader->fault == NULL) {
        reader->fault = fault;
        reader->fault_offset = reader->offset;
    }
    return 0;
}

/* How many bytes are left after the reader's offset. */
static unsigned long jmf_reader_left(const JmfReader *reader)
{
    return reader->length - reader->offset;
}

/* Checks that `count` more bytes are there, and returns a pointer to
   them, moving the offset past them. Returns NULL, after recording the
   fault, when they run past the end. */
static const unsigned char *jmf_reader_take(
    JmfReader *reader, unsigned long count)
{

    const unsigned char *start;

    if (count > jmf_reader_left(reader)) {
        jmf_reader_fail(reader, "a field runs past the end of the file");
        return NULL;
    }
    start = reader->bytes + reader->offset;
    reader->offset += count;
    return start;
}

/* The 4 bytes at `bytes` as a little-endian unsigned number. */
static unsigned int jmf_reader_unsigned_from(const unsigned char *bytes)
{
    return (unsigned int)bytes[0]
        | ((unsigned int)bytes[1] << 8)
        | ((unsigned int)bytes[2] << 16)
        | ((unsigned int)bytes[3] << 24);
}

/* Reads a byte. */
static int jmf_reader_byte(JmfReader *reader, unsigned char *value)
{

    const unsigned char *bytes = jmf_reader_take(reader, 1);

    if (bytes == NULL) {
        return 0;
    }
    *value = bytes[0];
    return 1;
}

/* Reads `count` bytes as they are, such as unknown or padding bytes. */
static int jmf_reader_raw(
    JmfReader *reader, unsigned char *value, unsigned long count)
{

    const unsigned char *bytes = jmf_reader_take(reader, count);

    if (bytes == NULL) {
        return 0;
    }
    memcpy(value, bytes, count);
    return 1;
}

/* Reads an int16, two's complement. */
static int jmf_reader_int16(JmfReader *reader, short *value)
{

    unsigned int bits;
    const unsigned char *bytes = jmf_reader_take(reader, 2);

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
static int jmf_reader_int32(JmfReader *reader, long *value)
{

    unsigned long bits;
    const unsigned char *bytes = jmf_reader_take(reader, 4);

    if (bytes == NULL) {
        return 0;
    }
    bits = (unsigned long)jmf_reader_unsigned_from(bytes);
    if (bits >= 0x80000000UL) {
        *value = (long)(bits - 0x80000000UL) - 2147483647L - 1L;
    } else {
        *value = (long)bits;
    }
    return 1;
}

/* Reads a float. Its bits are copied into a `float` as they are, so
   this assumes IEEE 754 single precision. */
static int jmf_reader_float(JmfReader *reader, float *value)
{

    unsigned int bits;
    const unsigned char *bytes = jmf_reader_take(reader, 4);

    if (bytes == NULL) {
        return 0;
    }
    bits = jmf_reader_unsigned_from(bytes);
    memcpy(value, &bits, sizeof *value);
    return 1;
}

/* Reads a double. Its bits are copied into a `double` as they are, so
   this assumes IEEE 754 double precision. The two 4-byte halves go in
   the order the host keeps the bytes of an `unsigned int`, found by
   looking at the first byte of the number 1. */
static int jmf_reader_double(JmfReader *reader, double *value)
{

    unsigned int one = 1;
    unsigned char first_byte;
    unsigned int low;
    unsigned int high;
    unsigned int halves[2];
    const unsigned char *bytes = jmf_reader_take(reader, 8);

    if (bytes == NULL) {
        return 0;
    }
    low = jmf_reader_unsigned_from(bytes);
    high = jmf_reader_unsigned_from(bytes + 4);
    memcpy(&first_byte, &one, 1);
    if (first_byte == 1) {
        halves[0] = low;
        halves[1] = high;
    } else {
        halves[0] = high;
        halves[1] = low;
    }
    memcpy(value, halves, sizeof *value);
    return 1;
}

/* Reads a vector. */
static int jmf_reader_vector(JmfReader *reader, JmfVector *value)
{
    return jmf_reader_float(reader, &value->x)
        && jmf_reader_float(reader, &value->y)
        && jmf_reader_float(reader, &value->z);
}

/* Reads a colour. */
static int jmf_reader_colour(JmfReader *reader, JmfColour *value)
{
    return jmf_reader_byte(reader, &value->red)
        && jmf_reader_byte(reader, &value->green)
        && jmf_reader_byte(reader, &value->blue)
        && jmf_reader_byte(reader, &value->alpha);
}

/* Reads a text, refusing a negative length other than -1, a length
   that runs past the end, and a zero byte within the text. */
static int jmf_reader_text(JmfReader *reader, JmfText *text)
{

    long length;
    const unsigned char *bytes;

    if (!jmf_reader_int32(reader, &length)) {
        return 0;
    }
    if (length == -1) {
        text->length = -1;
        text->bytes = NULL;
        return 1;
    }
    if (length < 0) {
        return jmf_reader_fail(reader, "a text has a negative length");
    }
    bytes = jmf_reader_take(reader, (unsigned long)length);
    if (bytes == NULL) {
        return 0;
    }
    if (memchr(bytes, 0, (size_t)length) != NULL) {
        return jmf_reader_fail(reader, "a text holds a zero byte");
    }
    text->bytes = (char *)malloc((size_t)length + 1);
    if (text->bytes == NULL) {
        return jmf_reader_fail(reader, "out of memory");
    }
    memcpy(text->bytes, bytes, (size_t)length);
    text->bytes[length] = 0;
    text->length = length;
    return 1;
}

/* Reads a texture name, a char[64] that must hold a zero. */
static int jmf_reader_texture_name(JmfReader *reader, char *name)
{

    const unsigned char *bytes = jmf_reader_take(reader, 64);

    if (bytes == NULL) {
        return 0;
    }
    if (memchr(bytes, 0, 64) == NULL) {
        return jmf_reader_fail(reader, "a texture name has no zero byte");
    }
    memcpy(name, bytes, 64);
    return 1;
}

/* Reads a count, refusing a negative one, and one whose items, each
   at least `item_length` bytes long, would run past the end. */
static int jmf_reader_count(
    JmfReader *reader, long *count, unsigned long item_length)
{
    if (!jmf_reader_int32(reader, count)) {
        return 0;
    }
    if (*count < 0) {
        return jmf_reader_fail(reader, "a count is negative");
    }
    if ((unsigned long)*count > jmf_reader_left(reader) / item_length) {
        return jmf_reader_fail(reader, "a count runs past the end of the file");
    }
    return 1;
}

/* Allocates `count` items of `size` bytes each, set to zero, so that
   `jmf_free` can free a part read only in part. Returns NULL for a
   count of 0, and NULL after recording the fault when memory runs out;
   the caller tells the two apart by `reader->fault`. */
static void *jmf_reader_allocate(JmfReader *reader, long count, size_t size)
{

    void *items;

    if (count == 0) {
        return NULL;
    }
    items = calloc((size_t)count, size);
    if (items == NULL) {
        jmf_reader_fail(reader, "out of memory");
    }
    return items;
}

/* The smallest number of bytes each kind of item takes in the file,
   used to check counts before allocating. A text takes at least its
   4-byte length. */
static const unsigned long jmf_reader_text_least = 4;
static const unsigned long jmf_reader_group_length = 20;
static const unsigned long jmf_reader_visgroup_least = 4 + 9;
static const unsigned long jmf_reader_camera_length = 32;
static const unsigned long jmf_reader_path_least = 4 + 4 + 16;
static const unsigned long jmf_reader_node_least = 4 + 4 + 36;
static const unsigned long jmf_reader_setting_least = 4 + 4;
static const unsigned long jmf_reader_visgroup_id_length = 4;
static const unsigned long jmf_reader_solid_least = 20 + 4 + 4;
static const unsigned long jmf_reader_corner_length = 24;
static const unsigned long jmf_reader_patch_point_count = 1024;

/* The length of a surface in the version being read. */
static unsigned long jmf_reader_surface_length(const JmfReader *reader)
{
    return reader->version >= 119 ? 128 : 124;
}

/* Reads `count` settings into a new array. */
static int jmf_reader_settings(
    JmfReader *reader, long count, JmfSetting **settings)
{

    long i;

    *settings = (JmfSetting *)jmf_reader_allocate(
        reader, count, sizeof **settings);
    if (reader->fault != NULL) {
        return 0;
    }
    for (i = 0; i < count; i++) {
        if (!jmf_reader_text(reader, &(*settings)[i].key)
            || !jmf_reader_text(reader, &(*settings)[i].value)) {
            return 0;
        }
    }
    return 1;
}

/* Reads a count of visgroup ids and the ids into a new array. */
static int jmf_reader_visgroup_ids(JmfReader *reader, long *count, long **ids)
{

    long i;

    if (!jmf_reader_count(reader, count, jmf_reader_visgroup_id_length)) {
        return 0;
    }
    *ids = (long *)jmf_reader_allocate(reader, *count, sizeof **ids);
    if (reader->fault != NULL) {
        return 0;
    }
    for (i = 0; i < *count; i++) {
        if (!jmf_reader_int32(reader, &(*ids)[i])) {
            return 0;
        }
    }
    return 1;
}

/* Reads the export paths (versions 115 and later). */
static int jmf_reader_export_paths(JmfReader *reader, JmfFile *file)
{

    long i;

    if (!jmf_reader_count(
            reader, &file->export_path_count, jmf_reader_text_least)) {
        return 0;
    }
    file->export_paths = (JmfText *)jmf_reader_allocate(
        reader, file->export_path_count, sizeof *file->export_paths);
    if (reader->fault != NULL) {
        return 0;
    }
    for (i = 0; i < file->export_path_count; i++) {
        if (!jmf_reader_text(reader, &file->export_paths[i])) {
            return 0;
        }
    }
    return 1;
}

/* Reads one background picture (version 122 only). */
static int jmf_reader_background_picture(
    JmfReader *reader, JmfBackgroundPicture *picture)
{
    return jmf_reader_text(reader, &picture->path)
        && jmf_reader_double(reader, &picture->scale)
        && jmf_reader_int32(reader, &picture->luminance)
        && jmf_reader_int32(reader, &picture->filtering)
        && jmf_reader_int32(reader, &picture->invert)
        && jmf_reader_int32(reader, &picture->offset_x)
        && jmf_reader_int32(reader, &picture->offset_y)
        && jmf_reader_raw(reader, picture->padding, 4);
}

/* Reads the groups. */
static int jmf_reader_groups(JmfReader *reader, JmfFile *file)
{

    long i;
    JmfGroup *group;

    if (!jmf_reader_count(
            reader, &file->group_count, jmf_reader_group_length)) {
        return 0;
    }
    file->groups = (JmfGroup *)jmf_reader_allocate(
        reader, file->group_count, sizeof *file->groups);
    if (reader->fault != NULL) {
        return 0;
    }
    for (i = 0; i < file->group_count; i++) {
        group = &file->groups[i];
        if (!jmf_reader_int32(reader, &group->id)
            || !jmf_reader_int32(reader, &group->parent_id)
            || !jmf_reader_int32(reader, &group->flags)
            || !jmf_reader_int32(reader, &group->object_count)
            || !jmf_reader_colour(reader, &group->colour)) {
            return 0;
        }
    }
    return 1;
}

/* Reads the visgroups. */
static int jmf_reader_visgroups(JmfReader *reader, JmfFile *file)
{

    long i;
    JmfVisgroup *visgroup;

    if (!jmf_reader_count(
            reader, &file->visgroup_count, jmf_reader_visgroup_least)) {
        return 0;
    }
    file->visgroups = (JmfVisgroup *)jmf_reader_allocate(
        reader, file->visgroup_count, sizeof *file->visgroups);
    if (reader->fault != NULL) {
        return 0;
    }
    for (i = 0; i < file->visgroup_count; i++) {
        visgroup = &file->visgroups[i];
        if (!jmf_reader_text(reader, &visgroup->name)
            || !jmf_reader_int32(reader, &visgroup->id)
            || !jmf_reader_colour(reader, &visgroup->colour)
            || !jmf_reader_byte(reader, &visgroup->visible)) {
            return 0;
        }
    }
    return 1;
}

/* Reads the cameras. */
static int jmf_reader_cameras(JmfReader *reader, JmfFile *file)
{

    long i;
    JmfCamera *camera;

    if (!jmf_reader_count(
            reader, &file->camera_count, jmf_reader_camera_length)) {
        return 0;
    }
    file->cameras = (JmfCamera *)jmf_reader_allocate(
        reader, file->camera_count, sizeof *file->cameras);
    if (reader->fault != NULL) {
        return 0;
    }
    for (i = 0; i < file->camera_count; i++) {
        camera = &file->cameras[i];
        if (!jmf_reader_vector(reader, &camera->eye)
            || !jmf_reader_vector(reader, &camera->look)
            || !jmf_reader_int32(reader, &camera->flags)
            || !jmf_reader_colour(reader, &camera->colour)) {
            return 0;
        }
    }
    return 1;
}

/* Reads one path node and its settings. */
static int jmf_reader_path_node(JmfReader *reader, JmfPathNode *node)
{
    return jmf_reader_text(reader, &node->name)
        && jmf_reader_text(reader, &node->pass_target)
        && jmf_reader_vector(reader, &node->position)
        && jmf_reader_vector(reader, &node->angles)
        && jmf_reader_int32(reader, &node->flags)
        && jmf_reader_colour(reader, &node->colour)
        && jmf_reader_count(
            reader, &node->setting_count, jmf_reader_setting_least)
        && jmf_reader_settings(reader, node->setting_count, &node->settings);
}

/* Reads the paths and their nodes. */
static int jmf_reader_paths(JmfReader *reader, JmfFile *file)
{

    long i;
    long j;
    JmfPath *path;

    if (!jmf_reader_count(reader, &file->path_count, jmf_reader_path_least)) {
        return 0;
    }
    file->paths = (JmfPath *)jmf_reader_allocate(
        reader, file->path_count, sizeof *file->paths);
    if (reader->fault != NULL) {
        return 0;
    }
    for (i = 0; i < file->path_count; i++) {
        path = &file->paths[i];
        if (!jmf_reader_text(reader, &path->class_name)
            || !jmf_reader_text(reader, &path->name)
            || !jmf_reader_int32(reader, &path->direction)
            || !jmf_reader_int32(reader, &path->flags)
            || !jmf_reader_colour(reader, &path->colour)
            || !jmf_reader_count(
                reader, &path->node_count, jmf_reader_node_least)) {
            return 0;
        }
        path->nodes = (JmfPathNode *)jmf_reader_allocate(
            reader, path->node_count, sizeof *path->nodes);
        if (reader->fault != NULL) {
            return 0;
        }
        for (j = 0; j < path->node_count; j++) {
            if (!jmf_reader_path_node(reader, &path->nodes[j])) {
                return 0;
            }
        }
    }
    return 1;
}

/* Reads a surface. Versions 112 and 115 have no `surface_flags`, so
   the texture name comes 4 bytes earlier. */
static int jmf_reader_surface(JmfReader *reader, JmfSurface *surface)
{
    if (!jmf_reader_vector(reader, &surface->u_axis)
        || !jmf_reader_float(reader, &surface->u_shift)
        || !jmf_reader_vector(reader, &surface->v_axis)
        || !jmf_reader_float(reader, &surface->v_shift)
        || !jmf_reader_float(reader, &surface->u_scale)
        || !jmf_reader_float(reader, &surface->v_scale)
        || !jmf_reader_float(reader, &surface->rotation)
        || !jmf_reader_int32(reader, &surface->alignment)
        || !jmf_reader_int32(reader, &surface->value)
        || !jmf_reader_int32(reader, &surface->unknown)
        || !jmf_reader_int32(reader, &surface->contents)) {
        return 0;
    }
    if (reader->version >= 119
        && !jmf_reader_int32(reader, &surface->surface_flags)) {
        return 0;
    }
    return jmf_reader_texture_name(reader, surface->texture);
}

/* Reads one face and its corners. */
static int jmf_reader_face(JmfReader *reader, JmfFace *face)
{

    long i;
    JmfCorner *corner;

    if (!jmf_reader_int32(reader, &face->flags)
        || !jmf_reader_int32(reader, &face->corner_count)) {
        return 0;
    }
    if (face->corner_count < 0) {
        return jmf_reader_fail(reader, "a count is negative");
    }
    if (!jmf_reader_surface(reader, &face->surface)
        || !jmf_reader_vector(reader, &face->normal)
        || !jmf_reader_float(reader, &face->distance)
        || !jmf_reader_int32(reader, &face->axis)) {
        return 0;
    }
    if ((unsigned long)face->corner_count
        > jmf_reader_left(reader) / jmf_reader_corner_length) {
        return jmf_reader_fail(reader, "a count runs past the end of the file");
    }
    face->corners = (JmfCorner *)jmf_reader_allocate(
        reader, face->corner_count, sizeof *face->corners);
    if (reader->fault != NULL) {
        return 0;
    }
    for (i = 0; i < face->corner_count; i++) {
        corner = &face->corners[i];
        if (!jmf_reader_vector(reader, &corner->point)
            || !jmf_reader_float(reader, &corner->u)
            || !jmf_reader_float(reader, &corner->v)
            || !jmf_reader_int32(reader, &corner->selection)) {
            return 0;
        }
    }
    return 1;
}

/* Reads one patch and its grid of points. */
static int jmf_reader_patch(JmfReader *reader, JmfPatch *patch)
{

    unsigned long i;
    JmfPatchPoint *point;

    if (!jmf_reader_int32(reader, &patch->width)
        || !jmf_reader_int32(reader, &patch->height)
        || !jmf_reader_surface(reader, &patch->surface)
        || !jmf_reader_raw(reader, patch->unknown, 4)) {
        return 0;
    }
    for (i = 0; i < jmf_reader_patch_point_count; i++) {
        point = &patch->points[i];
        if (!jmf_reader_vector(reader, &point->position)
            || !jmf_reader_vector(reader, &point->normal)
            || !jmf_reader_float(reader, &point->u)
            || !jmf_reader_float(reader, &point->v)
            || !jmf_reader_int32(reader, &point->selection)) {
            return 0;
        }
    }
    return 1;
}

/* Reads one solid, its faces and its patches. The patch count comes
   first but the patches come last, after the faces. */
static int jmf_reader_solid(JmfReader *reader, JmfSolid *solid)
{

    long i;
    unsigned long face_least = 8 + jmf_reader_surface_length(reader) + 20;
    unsigned long patch_length = 8 + jmf_reader_surface_length(reader) + 4
        + jmf_reader_patch_point_count * 36;

    if (reader->version >= 119) {
        if (!jmf_reader_int32(reader, &solid->patch_count)) {
            return 0;
        }
        if (solid->patch_count < 0) {
            return jmf_reader_fail(reader, "a count is negative");
        }
        if (solid->patch_count > 1) {
            return jmf_reader_fail(
                reader, "a solid's patch count is above 1, a layout not known");
        }
    } else if (!jmf_reader_raw(reader, solid->unknown, 4)) {
        return 0;
    }
    if (!jmf_reader_int32(reader, &solid->flags)
        || !jmf_reader_int32(reader, &solid->group_id)
        || !jmf_reader_int32(reader, &solid->root_group_id)
        || !jmf_reader_colour(reader, &solid->colour)
        || !jmf_reader_visgroup_ids(
            reader, &solid->visgroup_id_count, &solid->visgroup_ids)
        || !jmf_reader_count(reader, &solid->face_count, face_least)) {
        return 0;
    }
    solid->faces = (JmfFace *)jmf_reader_allocate(
        reader, solid->face_count, sizeof *solid->faces);
    if (reader->fault != NULL) {
        return 0;
    }
    for (i = 0; i < solid->face_count; i++) {
        if (!jmf_reader_face(reader, &solid->faces[i])) {
            return 0;
        }
    }
    if ((unsigned long)solid->patch_count
        > jmf_reader_left(reader) / patch_length) {
        return jmf_reader_fail(reader, "a count runs past the end of the file");
    }
    solid->patches = (JmfPatch *)jmf_reader_allocate(
        reader, solid->patch_count, sizeof *solid->patches);
    if (reader->fault != NULL) {
        return 0;
    }
    for (i = 0; i < solid->patch_count; i++) {
        if (!jmf_reader_patch(reader, &solid->patches[i])) {
            return 0;
        }
    }
    return 1;
}

/* How many special keys an entity has in the version being read. */
static long jmf_reader_special_key_count(const JmfReader *reader)
{
    if (reader->version == 112) {
        return 1;
    }
    if (reader->version == 115) {
        return 4;
    }
    if (reader->version == 119) {
        return 12;
    }
    return 13;
}

/* Reads one entity: its class and editor fields, special keys, state,
   settings, visgroup ids and solids. */
static int jmf_reader_entity(JmfReader *reader, JmfEntity *entity)
{

    long i;

    if (!jmf_reader_text(reader, &entity->class_name)
        || !jmf_reader_vector(reader, &entity->origin)
        || !jmf_reader_int32(reader, &entity->flags)
        || !jmf_reader_int32(reader, &entity->group_id)
        || !jmf_reader_int32(reader, &entity->root_group_id)
        || !jmf_reader_colour(reader, &entity->colour)) {
        return 0;
    }

    entity->special_key_count = jmf_reader_special_key_count(reader);
    for (i = 0; i < 13; i++) {
        entity->special_keys[i].length = -1;
        entity->special_keys[i].bytes = NULL;
    }
    for (i = 0; i < entity->special_key_count; i++) {
        if (!jmf_reader_text(reader, &entity->special_keys[i])) {
            return 0;
        }
    }

    if (!jmf_reader_int32(reader, &entity->spawnflags)
        || !jmf_reader_vector(reader, &entity->angles)
        || !jmf_reader_int32(reader, &entity->rendering)
        || !jmf_reader_colour(reader, &entity->render_colour)
        || !jmf_reader_int32(reader, &entity->render_mode)
        || !jmf_reader_int32(reader, &entity->render_effect)
        || !jmf_reader_int16(reader, &entity->body)
        || !jmf_reader_int16(reader, &entity->skin)
        || !jmf_reader_int32(reader, &entity->sequence)
        || !jmf_reader_float(reader, &entity->frame_rate)
        || !jmf_reader_float(reader, &entity->scale)) {
        return 0;
    }
    if (reader->version >= 115
        && (!jmf_reader_float(reader, &entity->radius)
            || !jmf_reader_raw(reader, entity->unknown, 28))) {
        return 0;
    }

    if (!jmf_reader_count(
            reader, &entity->setting_count, jmf_reader_setting_least)
        || !jmf_reader_settings(
            reader, entity->setting_count, &entity->settings)
        || !jmf_reader_visgroup_ids(
            reader, &entity->visgroup_id_count, &entity->visgroup_ids)
        || !jmf_reader_count(
            reader, &entity->solid_count, jmf_reader_solid_least)) {
        return 0;
    }
    entity->solids = (JmfSolid *)jmf_reader_allocate(
        reader, entity->solid_count, sizeof *entity->solids);
    if (reader->fault != NULL) {
        return 0;
    }
    for (i = 0; i < entity->solid_count; i++) {
        if (!jmf_reader_solid(reader, &entity->solids[i])) {
            return 0;
        }
    }
    return 1;
}

/* Reads entities until the end of the file. The file stores no count,
   so the array grows, doubling its room, as entities are read. The new
   room is set to zeros, as `jmf_reader_allocate` sets its arrays. */
static int jmf_reader_entities(JmfReader *reader, JmfFile *file)
{

    long room = 0;
    long new_room;
    JmfEntity *larger;

    while (jmf_reader_left(reader) != 0) {
        if (file->entity_count == room) {
            new_room = room == 0 ? 16 : room * 2;
            larger = (JmfEntity *)realloc(
                file->entities, (size_t)new_room * sizeof *larger);
            if (larger == NULL) {
                return jmf_reader_fail(reader, "out of memory");
            }
            memset(
                larger + room, 0, (size_t)(new_room - room) * sizeof *larger);
            file->entities = larger;
            room = new_room;
        }
        file->entity_count++;
        if (!jmf_reader_entity(
                reader, &file->entities[file->entity_count - 1])) {
            return 0;
        }
    }
    return 1;
}

/* Reads the header, refusing a wrong magic or a version not covered. */
static int jmf_reader_header(JmfReader *reader, JmfHeader *header)
{
    if (!jmf_reader_raw(reader, (unsigned char *)header->magic, 4)) {
        return 0;
    }
    if (memcmp(header->magic, "JHMF", 4) != 0) {
        return jmf_reader_fail(reader, "the file does not start with JHMF");
    }
    if (!jmf_reader_int32(reader, &header->version)) {
        return 0;
    }
    if (header->version != 112 && header->version != 115
        && header->version != 119 && header->version != 121
        && header->version != 122) {
        return jmf_reader_fail(reader, "the version is not one covered");
    }
    reader->version = header->version;
    return 1;
}

/* Reads every part of the file in order. */
static int jmf_reader_file(JmfReader *reader, JmfFile *file)
{

    long i;

    for (i = 0; i < 3; i++) {
        file->background_pictures[i].path.length = -1;
    }
    if (!jmf_reader_header(reader, &file->header)) {
        return 0;
    }
    if (reader->version >= 115 && !jmf_reader_export_paths(reader, file)) {
        return 0;
    }
    if (reader->version == 122) {
        for (i = 0; i < 3; i++) {
            if (!jmf_reader_background_picture(
                    reader, &file->background_pictures[i])) {
                return 0;
            }
        }
    }
    return jmf_reader_groups(reader, file)
        && jmf_reader_visgroups(reader, file)
        && jmf_reader_vector(reader, &file->cordon.low)
        && jmf_reader_vector(reader, &file->cordon.high)
        && jmf_reader_cameras(reader, file)
        && jmf_reader_paths(reader, file)
        && jmf_reader_entities(reader, file);
}

JmfFile *jmf_read(
    const unsigned char *bytes, unsigned long length, JmfProblem *problem)
{

    JmfReader reader;
    JmfFile *file;

    reader.bytes = bytes;
    reader.length = length;
    reader.offset = 0;
    reader.version = 0;
    reader.fault = NULL;
    reader.fault_offset = 0;
    file = (JmfFile *)calloc(1, sizeof *file);
    if (file == NULL) {
        jmf_reader_fail(&reader, "out of memory");
    } else if (!jmf_reader_file(&reader, file)) {
        jmf_free(file);
        file = NULL;
    }
    if (file == NULL && problem != NULL) {
        problem->fault = reader.fault;
        problem->offset = reader.fault_offset;
    }
    return file;
}

/* Frees a text's bytes. */
static void jmf_reader_free_text(JmfText *text)
{
    free(text->bytes);
}

/* Frees an array of settings and their texts. */
static void jmf_reader_free_settings(JmfSetting *settings, long count)
{

    long i;

    if (settings == NULL) {
        return;
    }
    for (i = 0; i < count; i++) {
        jmf_reader_free_text(&settings[i].key);
        jmf_reader_free_text(&settings[i].value);
    }
    free(settings);
}

/* Frees one solid's arrays: its visgroup ids, its faces and their
   corners, and its patches. A part read only in part holds zeros, or
   NULL pointers, where reading stopped. */
static void jmf_reader_free_solid(JmfSolid *solid)
{

    long i;

    free(solid->visgroup_ids);
    if (solid->faces != NULL) {
        for (i = 0; i < solid->face_count; i++) {
            free(solid->faces[i].corners);
        }
        free(solid->faces);
    }
    free(solid->patches);
}

/* Frees one entity and everything in it. */
static void jmf_reader_free_entity(JmfEntity *entity)
{

    long i;

    jmf_reader_free_text(&entity->class_name);
    for (i = 0; i < 13; i++) {
        jmf_reader_free_text(&entity->special_keys[i]);
    }
    jmf_reader_free_settings(entity->settings, entity->setting_count);
    free(entity->visgroup_ids);
    if (entity->solids != NULL) {
        for (i = 0; i < entity->solid_count; i++) {
            jmf_reader_free_solid(&entity->solids[i]);
        }
        free(entity->solids);
    }
}

void jmf_free(JmfFile *file)
{

    long i;
    long j;
    JmfPath *path;

    if (file == NULL) {
        return;
    }
    if (file->export_paths != NULL) {
        for (i = 0; i < file->export_path_count; i++) {
            jmf_reader_free_text(&file->export_paths[i]);
        }
        free(file->export_paths);
    }
    for (i = 0; i < 3; i++) {
        jmf_reader_free_text(&file->background_pictures[i].path);
    }
    free(file->groups);
    if (file->visgroups != NULL) {
        for (i = 0; i < file->visgroup_count; i++) {
            jmf_reader_free_text(&file->visgroups[i].name);
        }
        free(file->visgroups);
    }
    free(file->cameras);
    if (file->paths != NULL) {
        for (i = 0; i < file->path_count; i++) {
            path = &file->paths[i];
            jmf_reader_free_text(&path->class_name);
            jmf_reader_free_text(&path->name);
            if (path->nodes != NULL) {
                for (j = 0; j < path->node_count; j++) {
                    jmf_reader_free_text(&path->nodes[j].name);
                    jmf_reader_free_text(&path->nodes[j].pass_target);
                    jmf_reader_free_settings(
                        path->nodes[j].settings, path->nodes[j].setting_count);
                }
                free(path->nodes);
            }
        }
        free(file->paths);
    }
    if (file->entities != NULL) {
        for (i = 0; i < file->entity_count; i++) {
            jmf_reader_free_entity(&file->entities[i]);
        }
        free(file->entities);
    }
    free(file);
}

#endif /* JMF_READER_IMPLEMENTATION */
