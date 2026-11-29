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


/* half_life_mdl_reader.h: a reference reader for Half-Life's `.mdl`
   models, version 10: model files and texture files, magic `IDST`, and
   sequence group files, magic `IDSQ`.

   This header reads a whole file, already in memory, into plain
   structs. `half_life_mdl_read` reads a model file or a texture file:
   the header, and every section its offsets place, with each sequence's
   events, pivots and animations, each model's vertices, normals and
   meshes, each mesh's triangle commands, and each texture's picture
   and colours. `half_life_mdl_read_sequence_group` reads a sequence
   group file, which holds only animations and cannot be read without
   the model it belongs to. It reads only; it has no writer. Every
   number in the file is little-endian.

   To use it, write

       #define HALF_LIFE_MDL_READER_IMPLEMENTATION
       #include "half_life_mdl_reader.h"

   in exactly one C file. Every other file includes the header without
   the define, and gets only the declarations. Then call
   `half_life_mdl_read` with a model file's bytes, look at the
   `HalfLifeMdlFile` it returns, and give it to `half_life_mdl_free` when
   done. For a sequence in group N above 0, read the group's file with
   `half_life_mdl_read_sequence_group`, and free it with
   `half_life_mdl_free_sequence_group` before freeing the model.
   `half_life_mdl_channel_value` gives a channel's value in a frame.

   An animation channel's data is kept as its runs, as the file holds
   them: each run's `valid` values and its `total` of frames. The reader
   reads runs until they cover the sequence's frames.

   A name is a char array: the name, a zero, and then zeros. A name may
   fill the array with no zero, so it is not always a C string. The
   reader keeps every name as its bytes.

   The reader checks every offset and count against the bytes there
   before it reads or allocates anything, and never reads past the end
   of the buffer. It refuses a file whose structure is damaged: a magic
   or version other than those above, a negative count, any part that
   runs past the end of the file, channel data that runs past it, and a
   triangle command that runs past it before its ending count of 0. It
   refuses an index that names something that does not exist: a bone's
   parent, the bone of a bone controller, attachment, hit box, vertex or
   normal, a sequence's group, and a corner's vertex or normal. It
   keeps the values of fields as they are, and does not refuse a value
   outside its usual range, such as a flag it does not know, a run whose
   `valid` exceeds its `total`, or a skin that names a texture in
   another file. It does not keep the padding between sections, nor
   bytes that no offset places.

   It assumes 8-bit bytes, a 32-bit `unsigned int`, and floats in IEEE
   754 form, kept in the same byte order as integers. Numbers are
   decoded from the file byte by byte, so the host's byte order does not
   matter otherwise. Memory comes from `malloc` and goes back through
   `free`. The reader holds no state between calls, so separate calls
   may run on separate threads. */

#ifndef HALF_LIFE_MDL_READER_H
#define HALF_LIFE_MDL_READER_H

/* A bone's six channels, in the order the file holds them. */
enum {
    HALF_LIFE_MDL_CHANNEL_X = 0,
    HALF_LIFE_MDL_CHANNEL_Y = 1,
    HALF_LIFE_MDL_CHANNEL_Z = 2,
    HALF_LIFE_MDL_CHANNEL_X_ROTATION = 3,
    HALF_LIFE_MDL_CHANNEL_Y_ROTATION = 4,
    HALF_LIFE_MDL_CHANNEL_Z_ROTATION = 5,
    HALF_LIFE_MDL_CHANNEL_COUNT = 6
};

/* The first 244 bytes of a model file or a texture file, as the file
   holds them. `magic` is `IDST`, with no zero. */
typedef struct HalfLifeMdlHeader {
    char magic[4];
    long version;
    char name[64];
    long length;
    float eye_position[3];
    float minimum[3];
    float maximum[3];
    float clip_minimum[3];
    float clip_maximum[3];
    long flags;
    long bone_count;
    long bone_offset;
    long bone_controller_count;
    long bone_controller_offset;
    long hitbox_count;
    long hitbox_offset;
    long sequence_count;
    long sequence_offset;
    long sequence_group_count;
    long sequence_group_offset;
    long texture_count;
    long texture_offset;
    long texture_data_offset;
    long skin_reference_count;
    long skin_family_count;
    long skin_offset;
    long body_part_count;
    long body_part_offset;
    long attachment_count;
    long attachment_offset;
    long sound_table;
    long sound_offset;
    long sound_groups;
    long sound_group_offset;
    long transition_count;
    long transition_offset;
} HalfLifeMdlHeader;

/* A bone. `parent` is -1 for none. For each channel,
   `bone_controllers` names the bone controller that moves it, or -1,
   `values` is its rest value, and `scales` how far one step of an
   animation value moves it. */
typedef struct HalfLifeMdlBone {
    char name[32];
    long parent;
    long flags;
    long bone_controllers[6];
    float values[6];
    float scales[6];
} HalfLifeMdlBone;

/* A bone controller. `start` and `end` are degrees for a rotation and
   units for a position; `index` is 0 to 3, or 4 for the mouth. */
typedef struct HalfLifeMdlBoneController {
    long bone;
    long type;
    float start;
    float end;
    long rest;
    long index;
} HalfLifeMdlBoneController;

/* An attachment: a point on a bone, in the bone's space. */
typedef struct HalfLifeMdlAttachment {
    char name[32];
    long type;
    long bone;
    float origin[3];
    float vectors[3][3];
} HalfLifeMdlAttachment;

/* A hit box, in its bone's space. */
typedef struct HalfLifeMdlHitbox {
    long bone;
    long group;
    float minimum[3];
    float maximum[3];
} HalfLifeMdlHitbox;

/* A run of a channel's data: `valid` values for its first frames, of
   `total` frames; its later frames repeat the last value. `values` is
   NULL when `valid` is 0. */
typedef struct HalfLifeMdlRun {
    unsigned int valid;
    unsigned int total;
    int *values;
} HalfLifeMdlRun;

/* A channel's data: `run_count` runs, NULL when the channel has no data
   and keeps its rest value. */
typedef struct HalfLifeMdlChannel {
    long run_count;
    HalfLifeMdlRun *runs;
} HalfLifeMdlChannel;

/* One bone's animation in one blend of a sequence: for each channel,
   the offset of its data from the start of this animation, 0 for none,
   and the data read from there. */
typedef struct HalfLifeMdlAnimation {
    unsigned int offsets[6];
    HalfLifeMdlChannel channels[6];
} HalfLifeMdlAnimation;

/* An event of a sequence. */
typedef struct HalfLifeMdlEvent {
    long frame;
    long event;
    long type;
    char options[64];
} HalfLifeMdlEvent;

/* A pivot of a sequence. */
typedef struct HalfLifeMdlPivot {
    float origin[3];
    long start;
    long end;
} HalfLifeMdlPivot;

/* A sequence, with its `event_count` events and `pivot_count` pivots,
   each array NULL when empty. `animations` holds `blend_count` times
   `bone_count` animations, every bone of the first blend first, for a
   sequence in group 0; it is NULL for a sequence in another group,
   whose animations are in that group's file. */
typedef struct HalfLifeMdlSequence {
    char name[32];
    float frames_per_second;
    long flags;
    long activity;
    long activity_weight;
    long event_count;
    long event_offset;
    long frame_count;
    long pivot_count;
    long pivot_offset;
    long motion_type;
    long motion_bone;
    float linear_movement[3];
    long automove_position_offset;
    long automove_angle_offset;
    float minimum[3];
    float maximum[3];
    long blend_count;
    long animation_offset;
    long blend_types[2];
    float blend_starts[2];
    float blend_ends[2];
    long blend_parent;
    long sequence_group;
    long entry_node;
    long exit_node;
    long node_flags;
    long next_sequence;
    HalfLifeMdlEvent *events;
    HalfLifeMdlPivot *pivots;
    HalfLifeMdlAnimation *animations;
} HalfLifeMdlSequence;

/* A sequence group. Group 0 is the model file; group N is its own
   file. */
typedef struct HalfLifeMdlSequenceGroup {
    char label[32];
    char name[64];
    long cache;
    long data;
} HalfLifeMdlSequenceGroup;

/* A corner of a triangle command: the model's vertex and normal, and
   where it falls on the texture, in pixels from its top left. */
typedef struct HalfLifeMdlCorner {
    int vertex;
    int normal;
    int s;
    int t;
} HalfLifeMdlCorner;

/* A triangle command: a strip of `count` corners when `count` is above
   0, a fan of -`count` corners when below. */
typedef struct HalfLifeMdlCommand {
    int count;
    HalfLifeMdlCorner *corners;
} HalfLifeMdlCommand;

/* A mesh, with its `command_count` triangle commands, not counting the
   ending count of 0; `commands` is NULL when there are none. */
typedef struct HalfLifeMdlMesh {
    long triangle_count;
    long command_offset;
    long skin_reference;
    long normal_count;
    long normal_offset;
    long command_count;
    HalfLifeMdlCommand *commands;
} HalfLifeMdlMesh;

/* A model, with its data: for each of its `vertex_count` vertices the
   bone it moves with and its position, for each of its `normal_count`
   normals the bone it turns with and its direction, each in the bone's
   space, and its `mesh_count` meshes. Each array is NULL when empty. */
typedef struct HalfLifeMdlModel {
    char name[64];
    long type;
    float bounding_radius;
    long mesh_count;
    long mesh_offset;
    long vertex_count;
    long vertex_bone_offset;
    long vertex_offset;
    long normal_count;
    long normal_bone_offset;
    long normal_offset;
    long group_count;
    long group_offset;
    unsigned char *vertex_bones;
    float (*vertices)[3];
    unsigned char *normal_bones;
    float (*normals)[3];
    HalfLifeMdlMesh *meshes;
} HalfLifeMdlModel;

/* A body part, with its `model_count` models, NULL when none. */
typedef struct HalfLifeMdlBodyPart {
    char name[64];
    long model_count;
    long base;
    long model_offset;
    HalfLifeMdlModel *models;
} HalfLifeMdlBodyPart;

/* A texture, with its picture of `width` by `height` bytes, one a
   pixel, in rows from the top, NULL when it has no pixels, and its 256
   colours, three bytes each: red, green, blue. */
typedef struct HalfLifeMdlTexture {
    char name[64];
    long flags;
    long width;
    long height;
    long offset;
    unsigned char *picture;
    unsigned char colours[768];
} HalfLifeMdlTexture;

/* A whole model file or texture file: its header, and each section as
   many as the header counts, each array NULL when empty. `transitions`
   is `transition_count` times `transition_count` bytes, in rows.
   `skins` is `skin_family_count` times `skin_reference_count` texture
   numbers, in rows. */
typedef struct HalfLifeMdlFile {
    HalfLifeMdlHeader header;
    HalfLifeMdlBone *bones;
    HalfLifeMdlBoneController *bone_controllers;
    HalfLifeMdlAttachment *attachments;
    HalfLifeMdlHitbox *hitboxes;
    HalfLifeMdlSequence *sequences;
    HalfLifeMdlSequenceGroup *sequence_groups;
    unsigned char *transitions;
    HalfLifeMdlBodyPart *body_parts;
    HalfLifeMdlTexture *textures;
    int *skins;
} HalfLifeMdlFile;

/* The first 76 bytes of a sequence group file, as the file holds them.
   `magic` is `IDSQ`, with no zero. */
typedef struct HalfLifeMdlSequenceGroupHeader {
    char magic[4];
    long version;
    char name[64];
    long length;
} HalfLifeMdlSequenceGroupHeader;

/* A whole sequence group file: its header, and for each of the model's
   `sequence_count` sequences, its `animation_counts` entry of
   animations, `blend_count` times `bone_count`, when the sequence is in
   this group; else NULL and 0. */
typedef struct HalfLifeMdlSequenceGroupFile {
    HalfLifeMdlSequenceGroupHeader header;
    long sequence_count;
    HalfLifeMdlAnimation **animations;
    long *animation_counts;
} HalfLifeMdlSequenceGroupFile;

/* Why a file was refused: a sentence, and the offset from the start of
   the file where the reader found the fault. */
typedef struct HalfLifeMdlProblem {
    const char *fault;
    unsigned long offset;
} HalfLifeMdlProblem;

/* Reads the `length` bytes at `bytes` as a model file or a texture
   file. Returns the file, or NULL when the file is refused or memory
   runs out; then, when `problem` is not NULL, fills it in, and "out of
   memory" is the fault when memory ran out. The result keeps no pointer
   to `bytes`. */
HalfLifeMdlFile *half_life_mdl_read(
    const unsigned char *bytes,
    unsigned long length,
    HalfLifeMdlProblem *problem);

/* Reads the `length` bytes at `bytes` as the file of sequence group
   `group`, 1 or above, of `model`, a model file that
   `half_life_mdl_read` returned. Returns the file, or NULL as
   `half_life_mdl_read` does; it also refuses a `group` the model does
   not have. The result keeps no pointer to `bytes` or `model`. */
HalfLifeMdlSequenceGroupFile *half_life_mdl_read_sequence_group(
    const unsigned char *bytes,
    unsigned long length,
    const HalfLifeMdlFile *model,
    long group,
    HalfLifeMdlProblem *problem);

/* Frees a file that `half_life_mdl_read` returned, and everything in
   it. Does nothing when `file` is NULL. */
void half_life_mdl_free(HalfLifeMdlFile *file);

/* Frees a file that `half_life_mdl_read_sequence_group` returned, and
   everything in it. Does nothing when `file` is NULL. */
void half_life_mdl_free_sequence_group(HalfLifeMdlSequenceGroupFile *file);

/* Gives `channel`'s stored value in frame `frame`, counting from 0:
   the run's value for that frame, or the run's last value for a frame
   past its `valid` values. Gives the last run's last value for a frame
   past every run, and 0 for a channel with no data or a run with no
   values. The value is in steps of the bone's `scales` entry, from its
   `values` entry. */
int half_life_mdl_channel_value(const HalfLifeMdlChannel *channel, long frame);

#endif /* HALF_LIFE_MDL_READER_H */

#ifdef HALF_LIFE_MDL_READER_IMPLEMENTATION

#include <stdlib.h>
#include <string.h>

/* These fail to compile when a type has another size than the reader
   assumes (see the head comment). */
typedef char half_life_mdl_reader_unsigned_int_has_4_bytes[
    sizeof(unsigned int) == 4 ? 1 : -1];
typedef char half_life_mdl_reader_float_has_4_bytes[
    sizeof(float) == 4 ? 1 : -1];

/* Where the reader is, and the first fault it found. */
typedef struct HalfLifeMdlReader {
    const unsigned char *bytes;
    unsigned long length;
    unsigned long offset;
    const char *fault;
    unsigned long fault_offset;
} HalfLifeMdlReader;

/* Records why the file is refused, keeping the first fault only.
   Always returns 0, so that a caller can write `return
   half_life_mdl_reader_fail(...)`. */
static int half_life_mdl_reader_fail(
    HalfLifeMdlReader *reader, const char *fault)
{
    if (reader->fault == NULL) {
        reader->fault = fault;
        reader->fault_offset = reader->offset > reader->length
            ? reader->length
            : reader->offset;
    }
    return 0;
}

/* Checks that `count` items of `size` bytes are there from `offset`,
   without multiplying first, so that nothing can overflow, and moves
   the reader to `offset`. */
static int half_life_mdl_reader_place(
    HalfLifeMdlReader *reader, long offset, long count, unsigned long size)
{
    if (count < 0) {
        return half_life_mdl_reader_fail(reader, "a count is negative");
    }
    if (count == 0) {
        return 1;
    }
    if (offset < 0 || (unsigned long)offset > reader->length
        || (unsigned long)count
            > (reader->length - (unsigned long)offset) / size) {
        return half_life_mdl_reader_fail(
            reader, "a part runs past the end of the file");
    }
    reader->offset = (unsigned long)offset;
    return 1;
}

/* Checks that `count` more bytes are there, and returns a pointer to
   them, moving the offset past them. Returns NULL, after recording the
   fault, when they run past the end. The offset is never past the end;
   the first test makes sure a slip elsewhere cannot make the length
   left wrap round. */
static const unsigned char *half_life_mdl_reader_take(
    HalfLifeMdlReader *reader, unsigned long count)
{

    const unsigned char *at;

    if (reader->offset > reader->length
        || count > reader->length - reader->offset) {
        half_life_mdl_reader_fail(
            reader, "a part runs past the end of the file");
        return NULL;
    }
    at = reader->bytes + reader->offset;
    reader->offset += count;
    return at;
}

/* Decodes the little-endian uint32 at `at`. */
static unsigned long half_life_mdl_reader_uint32_at(const unsigned char *at)
{
    return (unsigned long)at[0] | (unsigned long)at[1] << 8
        | (unsigned long)at[2] << 16 | (unsigned long)at[3] << 24;
}

/* Reads a little-endian int32. */
static int half_life_mdl_reader_int32(HalfLifeMdlReader *reader, long *value)
{

    const unsigned char *at = half_life_mdl_reader_take(reader, 4);
    unsigned long bits;

    if (at == NULL) {
        return 0;
    }
    bits = half_life_mdl_reader_uint32_at(at);
    *value = bits >= 0x80000000UL
        ? -(long)(0xFFFFFFFFUL - bits) - 1
        : (long)bits;
    return 1;
}

/* Reads `count` little-endian int32. */
static int half_life_mdl_reader_int32s(
    HalfLifeMdlReader *reader, long *values, int count)
{

    int i;

    for (i = 0; i < count; i++) {
        if (!half_life_mdl_reader_int32(reader, &values[i])) {
            return 0;
        }
    }
    return 1;
}

/* Reads a little-endian int16. */
static int half_life_mdl_reader_int16(HalfLifeMdlReader *reader, int *value)
{

    const unsigned char *at = half_life_mdl_reader_take(reader, 2);
    unsigned int bits;

    if (at == NULL) {
        return 0;
    }
    bits = (unsigned int)at[0] | (unsigned int)at[1] << 8;
    *value = bits >= 0x8000U ? -(int)(0xFFFFU - bits) - 1 : (int)bits;
    return 1;
}

/* Reads `count` little-endian floats. */
static int half_life_mdl_reader_floats(
    HalfLifeMdlReader *reader, float *values, int count)
{

    const unsigned char *at;
    unsigned int bits;
    int i;

    for (i = 0; i < count; i++) {
        at = half_life_mdl_reader_take(reader, 4);
        if (at == NULL) {
            return 0;
        }
        bits = (unsigned int)half_life_mdl_reader_uint32_at(at);
        memcpy(&values[i], &bits, sizeof values[i]);
    }
    return 1;
}

/* Reads `count` bytes as they are into `bytes`. */
static int half_life_mdl_reader_raw(
    HalfLifeMdlReader *reader, void *bytes, unsigned long count)
{

    const unsigned char *at = half_life_mdl_reader_take(reader, count);

    if (at == NULL) {
        return 0;
    }
    memcpy(bytes, at, count);
    return 1;
}

/* Allocates `count` items of `size` bytes, set to zero, so that the
   free functions can free a part read only in part. Returns NULL
   without a fault when `count` is 0 or below. The caller has checked
   that the items' bytes are in the file, so the size cannot overflow. */
static void *half_life_mdl_reader_allocate(
    HalfLifeMdlReader *reader, long count, size_t size)
{

    void *items;

    if (count <= 0) {
        return NULL;
    }
    items = calloc((size_t)count, size);
    if (items == NULL) {
        half_life_mdl_reader_fail(reader, "out of memory");
    }
    return items;
}

/* Places `count` items of `size` bytes at `offset`, and allocates
   `count` structs of `struct_size` bytes for them into `*items`. */
static int half_life_mdl_reader_section(
    HalfLifeMdlReader *reader,
    void **items,
    long offset,
    long count,
    unsigned long size,
    size_t struct_size)
{
    if (!half_life_mdl_reader_place(reader, offset, count, size)) {
        return 0;
    }
    *items = half_life_mdl_reader_allocate(reader, count, struct_size);
    return count == 0 || *items != NULL;
}

/* Refuses `index` when it is not -1 or below `count`, with `fault`.
   `none_allowed` allows -1. */
static int half_life_mdl_reader_index(
    HalfLifeMdlReader *reader,
    long index,
    long count,
    int none_allowed,
    const char *fault)
{
    if ((index == -1 && none_allowed) || (index >= 0 && index < count)) {
        return 1;
    }
    return half_life_mdl_reader_fail(reader, fault);
}

/* Reads the header of a model file or a texture file. */
static int half_life_mdl_reader_header(
    HalfLifeMdlReader *reader, HalfLifeMdlHeader *header)
{
    if (!half_life_mdl_reader_raw(reader, header->magic, 4)
        || !half_life_mdl_reader_int32(reader, &header->version)) {
        return 0;
    }
    if (memcmp(header->magic, "IDST", 4) != 0 || header->version != 10) {
        reader->offset = 0;
        return half_life_mdl_reader_fail(
            reader, "the magic and version are not IDST and 10");
    }
    return half_life_mdl_reader_raw(reader, header->name, 64)
        && half_life_mdl_reader_int32(reader, &header->length)
        && half_life_mdl_reader_floats(reader, header->eye_position, 3)
        && half_life_mdl_reader_floats(reader, header->minimum, 3)
        && half_life_mdl_reader_floats(reader, header->maximum, 3)
        && half_life_mdl_reader_floats(reader, header->clip_minimum, 3)
        && half_life_mdl_reader_floats(reader, header->clip_maximum, 3)
        && half_life_mdl_reader_int32(reader, &header->flags)
        && half_life_mdl_reader_int32(reader, &header->bone_count)
        && half_life_mdl_reader_int32(reader, &header->bone_offset)
        && half_life_mdl_reader_int32(reader, &header->bone_controller_count)
        && half_life_mdl_reader_int32(reader, &header->bone_controller_offset)
        && half_life_mdl_reader_int32(reader, &header->hitbox_count)
        && half_life_mdl_reader_int32(reader, &header->hitbox_offset)
        && half_life_mdl_reader_int32(reader, &header->sequence_count)
        && half_life_mdl_reader_int32(reader, &header->sequence_offset)
        && half_life_mdl_reader_int32(reader, &header->sequence_group_count)
        && half_life_mdl_reader_int32(reader, &header->sequence_group_offset)
        && half_life_mdl_reader_int32(reader, &header->texture_count)
        && half_life_mdl_reader_int32(reader, &header->texture_offset)
        && half_life_mdl_reader_int32(reader, &header->texture_data_offset)
        && half_life_mdl_reader_int32(reader, &header->skin_reference_count)
        && half_life_mdl_reader_int32(reader, &header->skin_family_count)
        && half_life_mdl_reader_int32(reader, &header->skin_offset)
        && half_life_mdl_reader_int32(reader, &header->body_part_count)
        && half_life_mdl_reader_int32(reader, &header->body_part_offset)
        && half_life_mdl_reader_int32(reader, &header->attachment_count)
        && half_life_mdl_reader_int32(reader, &header->attachment_offset)
        && half_life_mdl_reader_int32(reader, &header->sound_table)
        && half_life_mdl_reader_int32(reader, &header->sound_offset)
        && half_life_mdl_reader_int32(reader, &header->sound_groups)
        && half_life_mdl_reader_int32(reader, &header->sound_group_offset)
        && half_life_mdl_reader_int32(reader, &header->transition_count)
        && half_life_mdl_reader_int32(reader, &header->transition_offset);
}

/* Reads the bones, refusing a parent that does not exist. */
static int half_life_mdl_reader_bones(
    HalfLifeMdlReader *reader, HalfLifeMdlFile *file)
{

    const HalfLifeMdlHeader *header = &file->header;
    long i;

    if (!half_life_mdl_reader_section(
            reader,
            (void **)&file->bones,
            header->bone_offset,
            header->bone_count,
            112,
            sizeof *file->bones)) {
        return 0;
    }
    for (i = 0; i < header->bone_count; i++) {
        HalfLifeMdlBone *bone = &file->bones[i];
        if (!half_life_mdl_reader_raw(reader, bone->name, 32)
            || !half_life_mdl_reader_int32(reader, &bone->parent)
            || !half_life_mdl_reader_int32(reader, &bone->flags)
            || !half_life_mdl_reader_int32s(reader, bone->bone_controllers, 6)
            || !half_life_mdl_reader_floats(reader, bone->values, 6)
            || !half_life_mdl_reader_floats(reader, bone->scales, 6)
            || !half_life_mdl_reader_index(
                reader,
                bone->parent,
                header->bone_count,
                1,
                "a bone's parent does not exist")) {
            return 0;
        }
    }
    return 1;
}

/* Reads the bone controllers, the attachments and the hit boxes,
   refusing a bone that does not exist. */
static int half_life_mdl_reader_bone_parts(
    HalfLifeMdlReader *reader, HalfLifeMdlFile *file)
{

    const HalfLifeMdlHeader *header = &file->header;
    const char *fault = "a bone controller, attachment or hit box names "
                        "a bone that does not exist";
    long i;

    if (!half_life_mdl_reader_section(
            reader,
            (void **)&file->bone_controllers,
            header->bone_controller_offset,
            header->bone_controller_count,
            24,
            sizeof *file->bone_controllers)) {
        return 0;
    }
    for (i = 0; i < header->bone_controller_count; i++) {
        HalfLifeMdlBoneController *controller = &file->bone_controllers[i];
        if (!half_life_mdl_reader_int32(reader, &controller->bone)
            || !half_life_mdl_reader_int32(reader, &controller->type)
            || !half_life_mdl_reader_floats(reader, &controller->start, 1)
            || !half_life_mdl_reader_floats(reader, &controller->end, 1)
            || !half_life_mdl_reader_int32(reader, &controller->rest)
            || !half_life_mdl_reader_int32(reader, &controller->index)
            || !half_life_mdl_reader_index(
                reader, controller->bone, header->bone_count, 1, fault)) {
            return 0;
        }
    }
    if (!half_life_mdl_reader_section(
            reader,
            (void **)&file->attachments,
            header->attachment_offset,
            header->attachment_count,
            88,
            sizeof *file->attachments)) {
        return 0;
    }
    for (i = 0; i < header->attachment_count; i++) {
        HalfLifeMdlAttachment *attachment = &file->attachments[i];
        if (!half_life_mdl_reader_raw(reader, attachment->name, 32)
            || !half_life_mdl_reader_int32(reader, &attachment->type)
            || !half_life_mdl_reader_int32(reader, &attachment->bone)
            || !half_life_mdl_reader_floats(reader, attachment->origin, 3)
            || !half_life_mdl_reader_floats(reader, attachment->vectors[0], 3)
            || !half_life_mdl_reader_floats(reader, attachment->vectors[1], 3)
            || !half_life_mdl_reader_floats(reader, attachment->vectors[2], 3)
            || !half_life_mdl_reader_index(
                reader, attachment->bone, header->bone_count, 0, fault)) {
            return 0;
        }
    }
    if (!half_life_mdl_reader_section(
            reader,
            (void **)&file->hitboxes,
            header->hitbox_offset,
            header->hitbox_count,
            32,
            sizeof *file->hitboxes)) {
        return 0;
    }
    for (i = 0; i < header->hitbox_count; i++) {
        HalfLifeMdlHitbox *hitbox = &file->hitboxes[i];
        if (!half_life_mdl_reader_int32(reader, &hitbox->bone)
            || !half_life_mdl_reader_int32(reader, &hitbox->group)
            || !half_life_mdl_reader_floats(reader, hitbox->minimum, 3)
            || !half_life_mdl_reader_floats(reader, hitbox->maximum, 3)
            || !half_life_mdl_reader_index(
                reader, hitbox->bone, header->bone_count, 0, fault)) {
            return 0;
        }
    }
    return 1;
}

/* Reads a channel's runs from `offset` until they cover `frame_count`
   frames. Counts the runs first, so that it allocates once. */
static int half_life_mdl_reader_channel(
    HalfLifeMdlReader *reader,
    HalfLifeMdlChannel *channel,
    unsigned long offset,
    long frame_count)
{

    const char *fault = "a channel's data runs past the end of the file";
    unsigned long at = offset;
    long covered = 0;
    long count = 0;
    long i;
    unsigned int j;

    while (covered < frame_count) {
        unsigned int valid;
        if (at > reader->length || reader->length - at < 2) {
            reader->offset = at > reader->length ? reader->length : at;
            return half_life_mdl_reader_fail(reader, fault);
        }
        valid = reader->bytes[at];
        covered += reader->bytes[at + 1];
        if ((reader->length - at - 2) / 2 < valid) {
            reader->offset = at;
            return half_life_mdl_reader_fail(reader, fault);
        }
        at += 2 + 2 * (unsigned long)valid;
        count++;
    }
    channel->run_count = count;
    channel->runs = (HalfLifeMdlRun *)half_life_mdl_reader_allocate(
        reader, count, sizeof *channel->runs);
    if (count == 0) {
        return 1;
    }
    if (channel->runs == NULL) {
        return 0;
    }
    /* The count found every run inside the file, so `offset` is too. */
    reader->offset = offset;
    for (i = 0; i < count; i++) {
        HalfLifeMdlRun *run = &channel->runs[i];
        const unsigned char *header = half_life_mdl_reader_take(reader, 2);
        if (header == NULL) {
            return 0;
        }
        run->valid = header[0];
        run->total = header[1];
        run->values = (int *)half_life_mdl_reader_allocate(
            reader, (long)run->valid, sizeof *run->values);
        if (run->valid > 0 && run->values == NULL) {
            return 0;
        }
        for (j = 0; j < run->valid; j++) {
            if (!half_life_mdl_reader_int16(reader, &run->values[j])) {
                return 0;
            }
        }
    }
    return 1;
}

/* Reads a sequence's `blend_count` times `bone_count` animations from
   its `animation_offset`, and each channel's data. */
static int half_life_mdl_reader_animations(
    HalfLifeMdlReader *reader,
    HalfLifeMdlAnimation **animations,
    const HalfLifeMdlSequence *sequence,
    long bone_count)
{

    long count;
    long i;
    int channel;

    if (sequence->blend_count < 0) {
        return half_life_mdl_reader_fail(reader, "a count is negative");
    }
    if (bone_count > 0
        && sequence->blend_count > (long)(reader->length / 12) / bone_count) {
        return half_life_mdl_reader_fail(
            reader, "a part runs past the end of the file");
    }
    count = sequence->blend_count * bone_count;
    if (!half_life_mdl_reader_section(
            reader,
            (void **)animations,
            sequence->animation_offset,
            count,
            12,
            sizeof **animations)) {
        return 0;
    }
    for (i = 0; i < count; i++) {
        HalfLifeMdlAnimation *animation = &(*animations)[i];
        for (channel = 0; channel < 6; channel++) {
            int offset;
            if (!half_life_mdl_reader_int16(reader, &offset)) {
                return 0;
            }
            animation->offsets[channel] = (unsigned int)offset & 0xFFFFU;
        }
    }
    for (i = 0; i < count; i++) {
        HalfLifeMdlAnimation *animation = &(*animations)[i];
        unsigned long start = (unsigned long)sequence->animation_offset
            + (unsigned long)i * 12;
        for (channel = 0; channel < 6; channel++) {
            if (animation->offsets[channel] != 0
                && !half_life_mdl_reader_channel(
                    reader,
                    &animation->channels[channel],
                    start + animation->offsets[channel],
                    sequence->frame_count)) {
                return 0;
            }
        }
    }
    return 1;
}

/* Reads the sequences, their events and pivots, and the animations of
   those in group 0, refusing a group that does not exist. */
static int half_life_mdl_reader_sequences(
    HalfLifeMdlReader *reader, HalfLifeMdlFile *file)
{

    const HalfLifeMdlHeader *header = &file->header;
    long i;
    long j;

    if (!half_life_mdl_reader_section(
            reader,
            (void **)&file->sequences,
            header->sequence_offset,
            header->sequence_count,
            176,
            sizeof *file->sequences)) {
        return 0;
    }
    for (i = 0; i < header->sequence_count; i++) {
        HalfLifeMdlSequence *sequence = &file->sequences[i];
        if (!half_life_mdl_reader_raw(reader, sequence->name, 32)
            || !half_life_mdl_reader_floats(
                reader, &sequence->frames_per_second, 1)
            || !half_life_mdl_reader_int32(reader, &sequence->flags)
            || !half_life_mdl_reader_int32(reader, &sequence->activity)
            || !half_life_mdl_reader_int32(reader, &sequence->activity_weight)
            || !half_life_mdl_reader_int32(reader, &sequence->event_count)
            || !half_life_mdl_reader_int32(reader, &sequence->event_offset)
            || !half_life_mdl_reader_int32(reader, &sequence->frame_count)
            || !half_life_mdl_reader_int32(reader, &sequence->pivot_count)
            || !half_life_mdl_reader_int32(reader, &sequence->pivot_offset)
            || !half_life_mdl_reader_int32(reader, &sequence->motion_type)
            || !half_life_mdl_reader_int32(reader, &sequence->motion_bone)
            || !half_life_mdl_reader_floats(
                reader, sequence->linear_movement, 3)
            || !half_life_mdl_reader_int32(
                reader, &sequence->automove_position_offset)
            || !half_life_mdl_reader_int32(
                reader, &sequence->automove_angle_offset)
            || !half_life_mdl_reader_floats(reader, sequence->minimum, 3)
            || !half_life_mdl_reader_floats(reader, sequence->maximum, 3)
            || !half_life_mdl_reader_int32(reader, &sequence->blend_count)
            || !half_life_mdl_reader_int32(reader, &sequence->animation_offset)
            || !half_life_mdl_reader_int32s(reader, sequence->blend_types, 2)
            || !half_life_mdl_reader_floats(reader, sequence->blend_starts, 2)
            || !half_life_mdl_reader_floats(reader, sequence->blend_ends, 2)
            || !half_life_mdl_reader_int32(reader, &sequence->blend_parent)
            || !half_life_mdl_reader_int32(reader, &sequence->sequence_group)
            || !half_life_mdl_reader_int32(reader, &sequence->entry_node)
            || !half_life_mdl_reader_int32(reader, &sequence->exit_node)
            || !half_life_mdl_reader_int32(reader, &sequence->node_flags)
            || !half_life_mdl_reader_int32(reader, &sequence->next_sequence)
            || !half_life_mdl_reader_index(
                reader,
                sequence->sequence_group,
                header->sequence_group_count,
                0,
                "a sequence's group does not exist")) {
            return 0;
        }
    }
    for (i = 0; i < header->sequence_count; i++) {
        HalfLifeMdlSequence *sequence = &file->sequences[i];
        if (!half_life_mdl_reader_section(
                reader,
                (void **)&sequence->events,
                sequence->event_offset,
                sequence->event_count,
                76,
                sizeof *sequence->events)) {
            return 0;
        }
        for (j = 0; j < sequence->event_count; j++) {
            HalfLifeMdlEvent *event = &sequence->events[j];
            if (!half_life_mdl_reader_int32(reader, &event->frame)
                || !half_life_mdl_reader_int32(reader, &event->event)
                || !half_life_mdl_reader_int32(reader, &event->type)
                || !half_life_mdl_reader_raw(reader, event->options, 64)) {
                return 0;
            }
        }
        if (!half_life_mdl_reader_section(
                reader,
                (void **)&sequence->pivots,
                sequence->pivot_offset,
                sequence->pivot_count,
                20,
                sizeof *sequence->pivots)) {
            return 0;
        }
        for (j = 0; j < sequence->pivot_count; j++) {
            HalfLifeMdlPivot *pivot = &sequence->pivots[j];
            if (!half_life_mdl_reader_floats(reader, pivot->origin, 3)
                || !half_life_mdl_reader_int32(reader, &pivot->start)
                || !half_life_mdl_reader_int32(reader, &pivot->end)) {
                return 0;
            }
        }
        if (sequence->sequence_group == 0
            && !half_life_mdl_reader_animations(
                reader, &sequence->animations, sequence, header->bone_count)) {
            return 0;
        }
    }
    return 1;
}

/* Reads the sequence groups and the transition table. */
static int half_life_mdl_reader_groups(
    HalfLifeMdlReader *reader, HalfLifeMdlFile *file)
{

    const HalfLifeMdlHeader *header = &file->header;
    long count = header->transition_count;
    long i;

    if (!half_life_mdl_reader_section(
            reader,
            (void **)&file->sequence_groups,
            header->sequence_group_offset,
            header->sequence_group_count,
            104,
            sizeof *file->sequence_groups)) {
        return 0;
    }
    for (i = 0; i < header->sequence_group_count; i++) {
        HalfLifeMdlSequenceGroup *group = &file->sequence_groups[i];
        if (!half_life_mdl_reader_raw(reader, group->label, 32)
            || !half_life_mdl_reader_raw(reader, group->name, 64)
            || !half_life_mdl_reader_int32(reader, &group->cache)
            || !half_life_mdl_reader_int32(reader, &group->data)) {
            return 0;
        }
    }
    if (count < 0) {
        return half_life_mdl_reader_fail(reader, "a count is negative");
    }
    if (count > 0 && count > (long)(reader->length / (unsigned long)count)) {
        return half_life_mdl_reader_fail(
            reader, "a part runs past the end of the file");
    }
    if (!half_life_mdl_reader_section(
            reader,
            (void **)&file->transitions,
            header->transition_offset,
            count * count,
            1,
            1)) {
        return 0;
    }
    return count == 0
        || half_life_mdl_reader_raw(
            reader, file->transitions, (unsigned long)(count * count));
}

/* Reads a mesh's triangle commands from its `command_offset` up to the
   ending count of 0, refusing a corner whose vertex or normal does not
   exist. Counts the commands first, so that it allocates once. */
static int half_life_mdl_reader_commands(
    HalfLifeMdlReader *reader,
    HalfLifeMdlMesh *mesh,
    const HalfLifeMdlModel *model)
{

    long count = 0;
    long i;
    int j;
    int command_count;

    if (!half_life_mdl_reader_place(reader, mesh->command_offset, 1, 2)) {
        return 0;
    }
    for (;;) {
        int corners;
        if (!half_life_mdl_reader_int16(reader, &command_count)) {
            return 0;
        }
        if (command_count == 0) {
            break;
        }
        corners = command_count < 0 ? -command_count : command_count;
        if (half_life_mdl_reader_take(reader, (unsigned long)corners * 8)
            == NULL) {
            return 0;
        }
        count++;
    }
    mesh->command_count = count;
    mesh->commands = (HalfLifeMdlCommand *)half_life_mdl_reader_allocate(
        reader, count, sizeof *mesh->commands);
    if (count > 0 && mesh->commands == NULL) {
        return 0;
    }
    reader->offset = (unsigned long)mesh->command_offset;
    for (i = 0; i < count; i++) {
        HalfLifeMdlCommand *command = &mesh->commands[i];
        int corners;
        if (!half_life_mdl_reader_int16(reader, &command->count)) {
            return 0;
        }
        corners = command->count < 0 ? -command->count : command->count;
        command->corners = (HalfLifeMdlCorner *)half_life_mdl_reader_allocate(
            reader, (long)corners, sizeof *command->corners);
        if (command->corners == NULL) {
            return 0;
        }
        for (j = 0; j < corners; j++) {
            HalfLifeMdlCorner *corner = &command->corners[j];
            if (!half_life_mdl_reader_int16(reader, &corner->vertex)
                || !half_life_mdl_reader_int16(reader, &corner->normal)
                || !half_life_mdl_reader_int16(reader, &corner->s)
                || !half_life_mdl_reader_int16(reader, &corner->t)
                || !half_life_mdl_reader_index(
                    reader,
                    corner->vertex,
                    model->vertex_count,
                    0,
                    "a corner names a vertex that does not exist")
                || !half_life_mdl_reader_index(
                    reader,
                    corner->normal,
                    model->normal_count,
                    0,
                    "a corner names a normal that does not exist")) {
                return 0;
            }
        }
    }
    return 1;
}

/* Reads `count` bone numbers at `offset` into `*bones`, refusing one
   that does not exist, then `count` vectors at `vector_offset` into
   `*vectors`. */
static int half_life_mdl_reader_points(
    HalfLifeMdlReader *reader,
    unsigned char **bones,
    float (**vectors)[3],
    long count,
    long offset,
    long vector_offset,
    long bone_count)
{

    long i;

    if (!half_life_mdl_reader_section(
            reader, (void **)bones, offset, count, 1, 1)
        || (count > 0 && !half_life_mdl_reader_raw(
            reader, *bones, (unsigned long)count))) {
        return 0;
    }
    for (i = 0; i < count; i++) {
        if ((long)(*bones)[i] >= bone_count) {
            return half_life_mdl_reader_fail(
                reader, "a vertex or normal names a bone that does not exist");
        }
    }
    if (!half_life_mdl_reader_section(
        reader, (void **)vectors, vector_offset, count, 12, sizeof **vectors)) {
        return 0;
    }
    for (i = 0; i < count; i++) {
        if (!half_life_mdl_reader_floats(reader, (*vectors)[i], 3)) {
            return 0;
        }
    }
    return 1;
}

/* Reads one model: its fields, its vertices, normals and meshes, and
   each mesh's commands. */
static int half_life_mdl_reader_model(
    HalfLifeMdlReader *reader, HalfLifeMdlModel *model, long bone_count)
{

    long i;

    if (!half_life_mdl_reader_raw(reader, model->name, 64)
        || !half_life_mdl_reader_int32(reader, &model->type)
        || !half_life_mdl_reader_floats(reader, &model->bounding_radius, 1)
        || !half_life_mdl_reader_int32(reader, &model->mesh_count)
        || !half_life_mdl_reader_int32(reader, &model->mesh_offset)
        || !half_life_mdl_reader_int32(reader, &model->vertex_count)
        || !half_life_mdl_reader_int32(reader, &model->vertex_bone_offset)
        || !half_life_mdl_reader_int32(reader, &model->vertex_offset)
        || !half_life_mdl_reader_int32(reader, &model->normal_count)
        || !half_life_mdl_reader_int32(reader, &model->normal_bone_offset)
        || !half_life_mdl_reader_int32(reader, &model->normal_offset)
        || !half_life_mdl_reader_int32(reader, &model->group_count)
        || !half_life_mdl_reader_int32(reader, &model->group_offset)) {
        return 0;
    }
    if (!half_life_mdl_reader_points(
            reader,
            &model->vertex_bones,
            &model->vertices,
            model->vertex_count,
            model->vertex_bone_offset,
            model->vertex_offset,
            bone_count)
        || !half_life_mdl_reader_points(
            reader,
            &model->normal_bones,
            &model->normals,
            model->normal_count,
            model->normal_bone_offset,
            model->normal_offset,
            bone_count)
        || !half_life_mdl_reader_section(
            reader,
            (void **)&model->meshes,
            model->mesh_offset,
            model->mesh_count,
            20,
            sizeof *model->meshes)) {
        return 0;
    }
    for (i = 0; i < model->mesh_count; i++) {
        HalfLifeMdlMesh *mesh = &model->meshes[i];
        if (!half_life_mdl_reader_int32(reader, &mesh->triangle_count)
            || !half_life_mdl_reader_int32(reader, &mesh->command_offset)
            || !half_life_mdl_reader_int32(reader, &mesh->skin_reference)
            || !half_life_mdl_reader_int32(reader, &mesh->normal_count)
            || !half_life_mdl_reader_int32(reader, &mesh->normal_offset)) {
            return 0;
        }
    }
    for (i = 0; i < model->mesh_count; i++) {
        if (!half_life_mdl_reader_commands(reader, &model->meshes[i], model)) {
            return 0;
        }
    }
    return 1;
}

/* Reads the body parts, then each body part's models. */
static int half_life_mdl_reader_body_parts(
    HalfLifeMdlReader *reader, HalfLifeMdlFile *file)
{

    const HalfLifeMdlHeader *header = &file->header;
    long i;
    long j;

    if (!half_life_mdl_reader_section(
            reader,
            (void **)&file->body_parts,
            header->body_part_offset,
            header->body_part_count,
            76,
            sizeof *file->body_parts)) {
        return 0;
    }
    for (i = 0; i < header->body_part_count; i++) {
        HalfLifeMdlBodyPart *part = &file->body_parts[i];
        if (!half_life_mdl_reader_raw(reader, part->name, 64)
            || !half_life_mdl_reader_int32(reader, &part->model_count)
            || !half_life_mdl_reader_int32(reader, &part->base)
            || !half_life_mdl_reader_int32(reader, &part->model_offset)) {
            return 0;
        }
    }
    for (i = 0; i < header->body_part_count; i++) {
        HalfLifeMdlBodyPart *part = &file->body_parts[i];
        if (!half_life_mdl_reader_section(
                reader,
                (void **)&part->models,
                part->model_offset,
                part->model_count,
                112,
                sizeof *part->models)) {
            return 0;
        }
        for (j = 0; j < part->model_count; j++) {
            reader->offset = (unsigned long)part->model_offset
                + (unsigned long)j * 112;
            if (!half_life_mdl_reader_model(
                    reader, &part->models[j], header->bone_count)) {
                return 0;
            }
        }
    }
    return 1;
}

/* Reads the textures with their pictures and colours, and the skin
   table. */
static int half_life_mdl_reader_textures(
    HalfLifeMdlReader *reader, HalfLifeMdlFile *file)
{

    const HalfLifeMdlHeader *header = &file->header;
    long families = header->skin_family_count;
    long references = header->skin_reference_count;
    long i;

    if (!half_life_mdl_reader_section(
            reader,
            (void **)&file->textures,
            header->texture_offset,
            header->texture_count,
            80,
            sizeof *file->textures)) {
        return 0;
    }
    for (i = 0; i < header->texture_count; i++) {
        HalfLifeMdlTexture *texture = &file->textures[i];
        if (!half_life_mdl_reader_raw(reader, texture->name, 64)
            || !half_life_mdl_reader_int32(reader, &texture->flags)
            || !half_life_mdl_reader_int32(reader, &texture->width)
            || !half_life_mdl_reader_int32(reader, &texture->height)
            || !half_life_mdl_reader_int32(reader, &texture->offset)) {
            return 0;
        }
    }
    for (i = 0; i < header->texture_count; i++) {
        HalfLifeMdlTexture *texture = &file->textures[i];
        if (texture->width < 0 || texture->height < 0) {
            return half_life_mdl_reader_fail(reader, "a count is negative");
        }
        if (texture->width > 0
            && texture->height > (long)(reader->length
                / (unsigned long)texture->width)) {
            return half_life_mdl_reader_fail(
                reader, "a part runs past the end of the file");
        }
        if (!half_life_mdl_reader_section(
                reader,
                (void **)&texture->picture,
                texture->offset,
                texture->width * texture->height + 768,
                1,
                1)
            || !half_life_mdl_reader_raw(
                reader,
                texture->picture,
                (unsigned long)(texture->width * texture->height))
            || !half_life_mdl_reader_raw(reader, texture->colours, 768)) {
            return 0;
        }
        if (texture->width * texture->height == 0) {
            free(texture->picture);
            texture->picture = NULL;
        }
    }
    if (families < 0 || references < 0) {
        return half_life_mdl_reader_fail(reader, "a count is negative");
    }
    if (references > 0 && families > (long)(reader->length / 2)
        / references) {
        return half_life_mdl_reader_fail(
            reader, "a part runs past the end of the file");
    }
    if (!half_life_mdl_reader_section(
            reader,
            (void **)&file->skins,
            header->skin_offset,
            families * references,
            2,
            sizeof *file->skins)) {
        return 0;
    }
    for (i = 0; i < families * references; i++) {
        if (!half_life_mdl_reader_int16(reader, &file->skins[i])) {
            return 0;
        }
    }
    return 1;
}

HalfLifeMdlFile *half_life_mdl_read(
    const unsigned char *bytes,
    unsigned long length,
    HalfLifeMdlProblem *problem)
{

    HalfLifeMdlReader reader;
    HalfLifeMdlFile *file;

    reader.bytes = bytes;
    reader.length = length;
    reader.offset = 0;
    reader.fault = NULL;
    reader.fault_offset = 0;
    file = (HalfLifeMdlFile *)calloc(1, sizeof *file);
    if (file == NULL) {
        half_life_mdl_reader_fail(&reader, "out of memory");
    } else if (!half_life_mdl_reader_header(&reader, &file->header)
        || !half_life_mdl_reader_bones(&reader, file)
        || !half_life_mdl_reader_bone_parts(&reader, file)
        || !half_life_mdl_reader_groups(&reader, file)
        || !half_life_mdl_reader_sequences(&reader, file)
        || !half_life_mdl_reader_body_parts(&reader, file)
        || !half_life_mdl_reader_textures(&reader, file)) {
        half_life_mdl_free(file);
        file = NULL;
    }
    if (file == NULL && problem != NULL) {
        problem->fault = reader.fault;
        problem->offset = reader.fault_offset;
    }
    return file;
}

HalfLifeMdlSequenceGroupFile *half_life_mdl_read_sequence_group(
    const unsigned char *bytes,
    unsigned long length,
    const HalfLifeMdlFile *model,
    long group,
    HalfLifeMdlProblem *problem)
{

    HalfLifeMdlReader reader;
    HalfLifeMdlSequenceGroupFile *file;
    HalfLifeMdlSequenceGroupHeader *header;
    long i;
    int read = 1;

    reader.bytes = bytes;
    reader.length = length;
    reader.offset = 0;
    reader.fault = NULL;
    reader.fault_offset = 0;
    file = (HalfLifeMdlSequenceGroupFile *)calloc(1, sizeof *file);
    if (file == NULL) {
        half_life_mdl_reader_fail(&reader, "out of memory");
        read = 0;
    }
    if (read && (group < 1 || group >= model->header.sequence_group_count)) {
        read = half_life_mdl_reader_fail(
            &reader, "the model has no such sequence group");
    }
    if (read) {
        header = &file->header;
        read = half_life_mdl_reader_raw(&reader, header->magic, 4)
            && half_life_mdl_reader_int32(&reader, &header->version);
        if (read && (memcmp(header->magic, "IDSQ", 4) != 0
                     || header->version != 10)) {
            reader.offset = 0;
            read = half_life_mdl_reader_fail(
                &reader, "the magic and version are not IDSQ and 10");
        }
        read = read && half_life_mdl_reader_raw(&reader, header->name, 64)
            && half_life_mdl_reader_int32(&reader, &header->length);
    }
    if (read) {
        file->sequence_count = model->header.sequence_count;
        file->animations =
            (HalfLifeMdlAnimation **)half_life_mdl_reader_allocate(
                &reader, file->sequence_count, sizeof *file->animations);
        file->animation_counts = (long *)half_life_mdl_reader_allocate(
            &reader, file->sequence_count, sizeof *file->animation_counts);
        read = file->sequence_count == 0
            || (file->animations != NULL && file->animation_counts != NULL);
    }
    for (i = 0; read && i < file->sequence_count; i++) {
        if (model->sequences[i].sequence_group == group) {
            file->animation_counts[i] =
                model->sequences[i].blend_count * model->header.bone_count;
            read = half_life_mdl_reader_animations(
                &reader,
                &file->animations[i],
                &model->sequences[i],
                model->header.bone_count);
        }
    }
    if (!read) {
        half_life_mdl_free_sequence_group(file);
        file = NULL;
    }
    if (file == NULL && problem != NULL) {
        problem->fault = reader.fault;
        problem->offset = reader.fault_offset;
    }
    return file;
}

/* Frees `count` animations and their channels' runs. */
static void half_life_mdl_reader_free_animations(
    HalfLifeMdlAnimation *animations, long count)
{

    long i;
    long j;
    int channel;

    if (animations == NULL) {
        return;
    }
    for (i = 0; i < count; i++) {
        for (channel = 0; channel < 6; channel++) {
            HalfLifeMdlChannel *data = &animations[i].channels[channel];
            if (data->runs != NULL) {
                for (j = 0; j < data->run_count; j++) {
                    free(data->runs[j].values);
                }
                free(data->runs);
            }
        }
    }
    free(animations);
}

/* Frees a model's data and its meshes' commands. */
static void half_life_mdl_reader_free_model(HalfLifeMdlModel *model)
{

    long i;
    long j;

    if (model->meshes != NULL) {
        for (i = 0; i < model->mesh_count; i++) {
            HalfLifeMdlMesh *mesh = &model->meshes[i];
            if (mesh->commands != NULL) {
                for (j = 0; j < mesh->command_count; j++) {
                    free(mesh->commands[j].corners);
                }
                free(mesh->commands);
            }
        }
        free(model->meshes);
    }
    free(model->vertex_bones);
    free(model->vertices);
    free(model->normal_bones);
    free(model->normals);
}

void half_life_mdl_free(HalfLifeMdlFile *file)
{

    long i;
    long j;

    if (file == NULL) {
        return;
    }
    if (file->sequences != NULL) {
        for (i = 0; i < file->header.sequence_count; i++) {
            HalfLifeMdlSequence *sequence = &file->sequences[i];
            free(sequence->events);
            free(sequence->pivots);
            half_life_mdl_reader_free_animations(
                sequence->animations,
                sequence->blend_count * file->header.bone_count);
        }
        free(file->sequences);
    }
    if (file->body_parts != NULL) {
        for (i = 0; i < file->header.body_part_count; i++) {
            HalfLifeMdlBodyPart *part = &file->body_parts[i];
            if (part->models != NULL) {
                for (j = 0; j < part->model_count; j++) {
                    half_life_mdl_reader_free_model(&part->models[j]);
                }
                free(part->models);
            }
        }
        free(file->body_parts);
    }
    if (file->textures != NULL) {
        for (i = 0; i < file->header.texture_count; i++) {
            free(file->textures[i].picture);
        }
        free(file->textures);
    }
    free(file->bones);
    free(file->bone_controllers);
    free(file->attachments);
    free(file->hitboxes);
    free(file->sequence_groups);
    free(file->transitions);
    free(file->skins);
    free(file);
}

void half_life_mdl_free_sequence_group(HalfLifeMdlSequenceGroupFile *file)
{

    long i;

    if (file == NULL) {
        return;
    }
    if (file->animations != NULL) {
        for (i = 0; i < file->sequence_count; i++) {
            half_life_mdl_reader_free_animations(
                file->animations[i],
                file->animation_counts == NULL ? 0 : file->animation_counts[i]);
        }
        free(file->animations);
    }
    free(file->animation_counts);
    free(file);
}

int half_life_mdl_channel_value(const HalfLifeMdlChannel *channel, long frame)
{

    long i;
    const HalfLifeMdlRun *run = NULL;

    for (i = 0; i < channel->run_count; i++) {
        run = &channel->runs[i];
        if (frame < (long)run->total) {
            if (run->valid == 0) {
                return 0;
            }
            return frame < (long)run->valid
                ? run->values[frame]
                : run->values[run->valid - 1];
        }
        frame -= (long)run->total;
    }
    if (run == NULL || run->valid == 0) {
        return 0;
    }
    return run->values[run->valid - 1];
}

#endif /* HALF_LIFE_MDL_READER_IMPLEMENTATION */
