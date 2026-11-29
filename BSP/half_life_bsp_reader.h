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

/* half_life_bsp_reader.h: a reference reader for Half-Life `.bsp` maps, version
   30.

   This header reads a whole compiled map, already in memory, into plain
   structs: the header and all 15 lumps. Records become arrays of
   structs; the entities stay as their text, and the visibility and
   lighting lumps stay as their bytes. Stored textures are read with
   their four pictures and their colours. It reads only; it has no
   writer. Every number in the file is little-endian, with no padding
   between fields.

   To use it, write

       #define HALF_LIFE_BSP_READER_IMPLEMENTATION
       #include "half_life_bsp_reader.h"

   in exactly one C file. Every other file includes the header without
   the define, and gets only the declarations. Then call
   `half_life_bsp_read` with the file's bytes, look at the
   `HalfLifeBspFile` it returns, and give it to `half_life_bsp_free` when
   done. `half_life_bsp_light_map_size` gives the size of a face's
   light-maps, and `half_life_bsp_visibility_row` decompresses a leaf's
   visibility row.

   Blue Shift's maps swap the first two lump entries of the header, so
   that entry 0 gives the planes and entry 1 the entities. The reader
   tells the two orders apart by the data: the entities' text starts
   with `{`, after any spaces, tabs and line ends, and the planes'
   length is a whole number of planes. When both lumps are empty, as in
   a map with nothing in it, the order makes no difference, and the
   reader takes the standard one. It
   keeps the header as the file holds it, and says which order it found
   in `lumps_swapped`.

   The reader checks every place, length and count against the bytes
   there before it reads or allocates anything, and never reads past
   the end of the buffer. It refuses a file whose structure is damaged:
   a version other than 30, a lump that runs past the end of the file
   or that is not a whole number of records, a texture place or picture
   past the end of the textures lump, and any index or run of records
   that points past the end of the lump it points into. It refuses a
   face whose light-maps, at the size the texture coordinates give, run
   past the end of a lighting lump that is not empty, and a leaf whose
   visibility row runs past the end of the visibility lump. In a map
   with an empty lighting lump, no face has light-maps, whatever its
   place says. It keeps the values of fields as
   they are, and does not refuse a value outside its usual range, such
   as a contents value it does not know. It does not keep the padding
   bytes between lumps.

   It assumes 8-bit bytes, a 32-bit `unsigned int`, and floats in IEEE
   754 form, kept in the same byte order as integers. Numbers are
   decoded from the file byte by byte, so the host's byte order does not
   matter otherwise. Memory comes from `malloc` and goes back through
   `free`. The reader holds no state between calls, so separate calls
   may run on separate threads. */

#ifndef HALF_LIFE_BSP_READER_H
#define HALF_LIFE_BSP_READER_H

/* The lumps, by their numbers in the standard order of the header. */
enum {
    HALF_LIFE_BSP_LUMP_ENTITIES = 0,
    HALF_LIFE_BSP_LUMP_PLANES = 1,
    HALF_LIFE_BSP_LUMP_TEXTURES = 2,
    HALF_LIFE_BSP_LUMP_VERTICES = 3,
    HALF_LIFE_BSP_LUMP_VISIBILITY = 4,
    HALF_LIFE_BSP_LUMP_NODES = 5,
    HALF_LIFE_BSP_LUMP_TEXINFO = 6,
    HALF_LIFE_BSP_LUMP_FACES = 7,
    HALF_LIFE_BSP_LUMP_LIGHTING = 8,
    HALF_LIFE_BSP_LUMP_CLIPNODES = 9,
    HALF_LIFE_BSP_LUMP_LEAVES = 10,
    HALF_LIFE_BSP_LUMP_MARKSURFACES = 11,
    HALF_LIFE_BSP_LUMP_EDGES = 12,
    HALF_LIFE_BSP_LUMP_SURFEDGES = 13,
    HALF_LIFE_BSP_LUMP_MODELS = 14,
    HALF_LIFE_BSP_LUMP_COUNT = 15
};

/* Three floats: a point or a direction. */
typedef struct HalfLifeBspVector {
    float x;
    float y;
    float z;
} HalfLifeBspVector;

/* Where a lump starts in the file, and its length in bytes. */
typedef struct HalfLifeBspLump {
    long place;
    long length;
} HalfLifeBspLump;

/* The first 124 bytes of the file, as the file holds them. In a Blue
   Shift map, `lumps[0]` is the planes and `lumps[1]` the entities. */
typedef struct HalfLifeBspHeader {
    long version;
    HalfLifeBspLump lumps[HALF_LIFE_BSP_LUMP_COUNT];
} HalfLifeBspHeader;

/* A plane: the points p where the dot product of `normal` and p is
   `distance`. `type` says which axis the normal lies along or
   nearest. */
typedef struct HalfLifeBspPlane {
    HalfLifeBspVector normal;
    float distance;
    long type;
} HalfLifeBspPlane;

/* A texture. `has_record` is 0 for a texture whose place is -1, which
   has no record; every other field is then 0. `name` is 16 bytes, kept
   as the file holds them, bytes after its zero included. `offsets` count
   from the start of the record; all four are 0 when the pictures are
   in a WAD file, and then `stored` is 0 and there are no pictures.
   Otherwise `pictures` are the full, half, quarter and eighth sizes,
   each a width and height divided by 1, 2, 4 and 8, rounded down, one
   byte a pixel in rows from the top; a picture with no pixels is NULL.
   The colours follow: `colour_count`, 256 colours of three bytes, red,
   green and blue, and `padding`, as the file holds them. */
typedef struct HalfLifeBspTexture {
    int has_record;
    char name[16];
    unsigned long width;
    unsigned long height;
    unsigned long offsets[4];
    int stored;
    unsigned char *pictures[4];
    unsigned int colour_count;
    unsigned char colours[256 * 3];
    unsigned char padding[2];
} HalfLifeBspTexture;

/* A node of the drawing tree. A child of 0 or more is a node; a child
   c below 0 is leaf -(c + 1). The faces on the node's plane are
   `face_count` faces from `first_face`. */
typedef struct HalfLifeBspNode {
    long plane;
    int children[2];
    int mins[3];
    int maxs[3];
    unsigned int first_face;
    unsigned int face_count;
} HalfLifeBspNode;

/* How a texture lies on faces: `s` and `t` are each an axis x, y, z
   and an offset. `flags` is 1 for a texture drawn without a
   light-map. */
typedef struct HalfLifeBspTexinfo {
    float s[4];
    float t[4];
    long texture;
    long flags;
} HalfLifeBspTexinfo;

/* A face. Its edges are `edge_count` surfedges from `first_edge`. Its
   light-maps start at `light_place` in the lighting lump, or it has
   none when that is -1; there is one for each of `styles` before the
   first 255. */
typedef struct HalfLifeBspFace {
    unsigned int plane;
    int side;
    long first_edge;
    int edge_count;
    int texinfo;
    unsigned char styles[4];
    long light_place;
} HalfLifeBspFace;

/* A node of a collision tree. A child of 0 or more is a clipnode; a
   child below 0 is the contents there. */
typedef struct HalfLifeBspClipnode {
    long plane;
    int children[2];
} HalfLifeBspClipnode;

/* A leaf. Its visibility row starts at `visibility_place` in the
   visibility lump, or it has none when that is -1. The faces seen in
   it are `marksurface_count` marksurfaces from `first_marksurface`. */
typedef struct HalfLifeBspLeaf {
    long contents;
    long visibility_place;
    int mins[3];
    int maxs[3];
    unsigned int first_marksurface;
    unsigned int marksurface_count;
    unsigned char ambient[4];
} HalfLifeBspLeaf;

/* An edge: the vertices it runs from and to. */
typedef struct HalfLifeBspEdge {
    unsigned int vertices[2];
} HalfLifeBspEdge;

/* A model: the world, for model 0, or a brush entity. `headnodes` are
   the roots of its four hulls' trees: for hull 0 a node, or below 0 a
   leaf -(root + 1); for hulls 1 to 3 a clipnode, or below 0 the
   contents of the whole hull. A root for hulls 1 to 3 may equal the
   number of clipnodes; it names no clipnode, and that hull has no
   collision tree. Its faces are
   `face_count` faces from `first_face`. */
typedef struct HalfLifeBspModel {
    HalfLifeBspVector mins;
    HalfLifeBspVector maxs;
    HalfLifeBspVector origin;
    long headnodes[4];
    long visible_leaves;
    long first_face;
    long face_count;
} HalfLifeBspModel;

/* A whole map. Each array holds as many records as its count says, and
   is NULL when there are none. `entities` is the entities' text,
   the lump's `entity_length` bytes as the file holds them, followed by
   a zero byte the reader adds, so it is always a C string. The game
   reads the text up to its first zero byte, which is usually the
   lump's last byte; any bytes after it are kept. `texture_places` are
   the places of the textures lump, -1 for a texture with no record,
   and `textures` the textures, in the same order. `visibility` and
   `lighting` are the lumps' bytes. `lumps_swapped` is 1 for a map with
   Blue Shift's header order. */
typedef struct HalfLifeBspFile {
    HalfLifeBspHeader header;
    int lumps_swapped;
    char *entities;
    long entity_length;
    HalfLifeBspPlane *planes;
    long plane_count;
    long *texture_places;
    HalfLifeBspTexture *textures;
    long texture_count;
    HalfLifeBspVector *vertices;
    long vertex_count;
    unsigned char *visibility;
    long visibility_length;
    HalfLifeBspNode *nodes;
    long node_count;
    HalfLifeBspTexinfo *texinfos;
    long texinfo_count;
    HalfLifeBspFace *faces;
    long face_count;
    unsigned char *lighting;
    long lighting_length;
    HalfLifeBspClipnode *clipnodes;
    long clipnode_count;
    HalfLifeBspLeaf *leaves;
    long leaf_count;
    unsigned int *marksurfaces;
    long marksurface_count;
    HalfLifeBspEdge *edges;
    long edge_count;
    long *surfedges;
    long surfedge_count;
    HalfLifeBspModel *models;
    long model_count;
} HalfLifeBspFile;

/* Why a file was refused: a sentence, and the offset from the start of
   the file where the reader found the fault. */
typedef struct HalfLifeBspProblem {
    const char *fault;
    unsigned long offset;
} HalfLifeBspProblem;

/* Reads the `length` bytes at `bytes` as a version 30 map. Returns the
   map, or NULL when the file is refused or memory runs out; then, when
   `problem` is not NULL, fills it in, and "out of memory" is the fault
   when memory ran out. The result keeps no pointer to `bytes`. */
HalfLifeBspFile *half_life_bsp_read(
    const unsigned char *bytes,
    unsigned long length,
    HalfLifeBspProblem *problem);

/* Frees a map that `half_life_bsp_read` returned, and everything in it. Does
   nothing when `file` is NULL. */
void half_life_bsp_free(HalfLifeBspFile *file);

/* Gives the size of the light-maps of face number `face`, in samples
   along s and along t, from its corners' texture coordinates. Returns 1
   and fills in `width` and `height`; returns 0 when `face` is not a
   face of `file`, or when its texture coordinates give no size of at
   most 65,536 samples each way, as for some faces with no light-map. */
int half_life_bsp_light_map_size(
    const HalfLifeBspFile *file, long face, long *width, long *height);

/* How many bytes a decompressed visibility row has: model 0's
   `visible_leaves`, plus 7, divided by 8. 0 for a map with no models. */
long half_life_bsp_visibility_row_length(const HalfLifeBspFile *file);

/* Decompresses the visibility row of leaf number `leaf` into `row`,
   which must hold `half_life_bsp_visibility_row_length` bytes. Bit i of the row
   is 1 when leaf i + 1 may be seen from this leaf. Returns 1, or 0
   when the leaf has no row: leaf 0, a leaf past model 0's
   `visible_leaves`, a leaf whose place is -1, and a leaf of a map with
   an empty visibility lump. */
int half_life_bsp_visibility_row(
    const HalfLifeBspFile *file, long leaf, unsigned char *row);

#endif /* HALF_LIFE_BSP_READER_H */

#ifdef HALF_LIFE_BSP_READER_IMPLEMENTATION

#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* These fail to compile when a type has another size than the reader
   assumes (see the head comment). */
typedef char half_life_bsp_reader_unsigned_int_has_4_bytes[
    sizeof(unsigned int) == 4 ? 1 : -1];
typedef char half_life_bsp_reader_float_has_4_bytes[
    sizeof(float) == 4 ? 1 : -1];

/* Where the reader is in the file, and the first fault it found. */
typedef struct HalfLifeBspReader {
    const unsigned char *bytes;
    unsigned long length;
    unsigned long offset;
    const char *fault;
    unsigned long fault_offset;
} HalfLifeBspReader;

/* Records why the file is refused, at `offset`, keeping the first
   fault only. Always returns 0, so that a caller can write `return
   half_life_bsp_reader_fail_at(...)`. */
static int half_life_bsp_reader_fail_at(
    HalfLifeBspReader *reader, unsigned long offset, const char *fault)
{
    if (reader->fault == NULL) {
        reader->fault = fault;
        reader->fault_offset = offset;
    }
    return 0;
}

/* Records a fault at the reader's offset. */
static int half_life_bsp_reader_fail(
    HalfLifeBspReader *reader, const char *fault)
{
    return half_life_bsp_reader_fail_at(reader, reader->offset, fault);
}

/* Decodes a little-endian uint32. */
static unsigned long half_life_bsp_reader_uint32_at(const unsigned char *at)
{
    return (unsigned long)at[0] | (unsigned long)at[1] << 8
        | (unsigned long)at[2] << 16 | (unsigned long)at[3] << 24;
}

/* Decodes a little-endian int32 without relying on the host's
   conversion of large unsigned values to signed ones. */
static long half_life_bsp_reader_int32_at(const unsigned char *at)
{

    unsigned long bits = half_life_bsp_reader_uint32_at(at);

    if (bits < 0x80000000UL) {
        return (long)bits;
    }
    return (long)(bits - 0x80000000UL) - 2147483647L - 1L;
}

/* Decodes a little-endian uint16. */
static unsigned int half_life_bsp_reader_uint16_at(const unsigned char *at)
{
    return (unsigned int)at[0] | (unsigned int)at[1] << 8;
}

/* Decodes a little-endian int16. */
static int half_life_bsp_reader_int16_at(const unsigned char *at)
{

    unsigned int bits = half_life_bsp_reader_uint16_at(at);

    if (bits < 0x8000U) {
        return (int)bits;
    }
    return (int)(bits - 0x8000U) - 32767 - 1;
}

/* Decodes a float through its bits; IEEE 754 is assumed. */
static float half_life_bsp_reader_float_at(const unsigned char *at)
{

    unsigned int bits = (unsigned int)half_life_bsp_reader_uint32_at(at);
    float value;

    memcpy(&value, &bits, sizeof value);
    return value;
}

static HalfLifeBspVector half_life_bsp_reader_vector_at(const unsigned char *at)
{

    HalfLifeBspVector vector;

    vector.x = half_life_bsp_reader_float_at(at);
    vector.y = half_life_bsp_reader_float_at(at + 4);
    vector.z = half_life_bsp_reader_float_at(at + 8);
    return vector;
}

/* Allocates `count` items of `size` bytes each, set to zero. Returns
   NULL for a count of 0, and NULL after recording the fault when memory
   runs out; the caller tells the two apart by `reader->fault`. */
static void *half_life_bsp_reader_allocate(
    HalfLifeBspReader *reader, long count, size_t size)
{

    void *items;

    if (count == 0) {
        return NULL;
    }
    items = calloc((size_t)count, size);
    if (items == NULL) {
        half_life_bsp_reader_fail(reader, "out of memory");
    }
    return items;
}

/* Copies `count` bytes from `at` into `*copy`, newly allocated, or NULL
   when `count` is 0. */
static int half_life_bsp_reader_copy(
    HalfLifeBspReader *reader,
    const unsigned char *at,
    unsigned long count,
    unsigned char **copy)
{
    if (count == 0) {
        return 1;
    }
    *copy = (unsigned char *)malloc(count);
    if (*copy == NULL) {
        return half_life_bsp_reader_fail(reader, "out of memory");
    }
    memcpy(*copy, at, count);
    return 1;
}

/* Reads the header, and checks that every lump lies inside the file. */
static int half_life_bsp_reader_header(
    HalfLifeBspReader *reader, HalfLifeBspHeader *header)
{

    int i;
    unsigned long place;
    unsigned long length;

    if (reader->length < 124) {
        return half_life_bsp_reader_fail(
            reader, "the file is shorter than its header");
    }
    header->version = half_life_bsp_reader_int32_at(reader->bytes);
    if (header->version != 30) {
        return half_life_bsp_reader_fail(reader, "the version is not 30");
    }
    for (i = 0; i < HALF_LIFE_BSP_LUMP_COUNT; i++) {
        reader->offset = 4 + 8 * (unsigned long)i;
        header->lumps[i].place =
            half_life_bsp_reader_int32_at(reader->bytes + reader->offset);
        header->lumps[i].length =
            half_life_bsp_reader_int32_at(reader->bytes + reader->offset + 4);
        if (header->lumps[i].place < 0 || header->lumps[i].length < 0) {
            return half_life_bsp_reader_fail(
                reader, "a lump's place or length is negative");
        }
        place = (unsigned long)header->lumps[i].place;
        length = (unsigned long)header->lumps[i].length;
        if (place > reader->length || length > reader->length - place) {
            return half_life_bsp_reader_fail(
                reader, "a lump runs past the end of the file");
        }
    }
    return 1;
}

/* Returns 1 when `lump` holds text that could be entities: its first
   byte that is not a space, tab, carriage return or line feed is `{`. */
static int half_life_bsp_reader_looks_like_entities(
    const HalfLifeBspReader *reader, const HalfLifeBspLump *lump)
{

    const unsigned char *at = reader->bytes + lump->place;
    long i = 0;

    while (i < lump->length
        && (at[i] == ' ' || at[i] == '\t' || at[i] == '\r'
            || at[i] == '\n')) {
        i++;
    }
    return i < lump->length && at[i] == '{';
}

/* Works out which header order the file uses, and gives the entry for
   lump `number` in the standard order. */
static const HalfLifeBspLump *half_life_bsp_reader_lump(
    const HalfLifeBspFile *file, int number)
{
    if (file->lumps_swapped && number < 2) {
        return &file->header.lumps[1 - number];
    }
    return &file->header.lumps[number];
}

/* Checks that lump `number` is a whole number of records of `size`
   bytes, gives their count, and points `*at` at the first. */
static int half_life_bsp_reader_records(
    HalfLifeBspReader *reader,
    const HalfLifeBspFile *file,
    int number,
    unsigned long size,
    long *count,
    const unsigned char **at)
{

    const HalfLifeBspLump *lump = half_life_bsp_reader_lump(file, number);

    reader->offset = (unsigned long)lump->place;
    if ((unsigned long)lump->length % size != 0) {
        return half_life_bsp_reader_fail(
            reader, "a lump is not a whole number of records");
    }
    *count = (long)((unsigned long)lump->length / size);
    *at = reader->bytes + lump->place;
    return 1;
}

/* Reads the entities: the lump's bytes as they are, which usually end
   with a zero byte and in a few maps do not, then a zero of the
   reader's own. */
static int half_life_bsp_reader_entities(
    HalfLifeBspReader *reader, HalfLifeBspFile *file)
{

    const HalfLifeBspLump *lump = half_life_bsp_reader_lump(
        file, HALF_LIFE_BSP_LUMP_ENTITIES);
    const unsigned char *at = reader->bytes + lump->place;

    reader->offset = (unsigned long)lump->place;
    file->entity_length = lump->length;
    file->entities = (char *)malloc((size_t)lump->length + 1);
    if (file->entities == NULL) {
        return half_life_bsp_reader_fail(reader, "out of memory");
    }
    memcpy(file->entities, at, (size_t)lump->length);
    file->entities[lump->length] = '\0';
    return 1;
}

/* Reads one texture record at `place` in the textures lump, of
   `length` bytes. */
static int half_life_bsp_reader_texture(
    HalfLifeBspReader *reader,
    const unsigned char *lump,
    unsigned long length,
    unsigned long lump_place,
    unsigned long place,
    HalfLifeBspTexture *texture)
{

    const unsigned char *at = lump + place;
    unsigned long left = length - place;
    unsigned long width;
    unsigned long height;
    unsigned long size;
    unsigned long end = 0;
    int i;

    reader->offset = lump_place + place;
    if (left < 40) {
        return half_life_bsp_reader_fail(
            reader, "a texture runs past the end of its lump");
    }
    texture->has_record = 1;
    memcpy(texture->name, at, 16);
    texture->width = half_life_bsp_reader_uint32_at(at + 16);
    texture->height = half_life_bsp_reader_uint32_at(at + 20);
    for (i = 0; i < 4; i++) {
        texture->offsets[i] = half_life_bsp_reader_uint32_at(at + 24 + 4 * i);
    }
    if (texture->offsets[0] == 0 && texture->offsets[1] == 0
        && texture->offsets[2] == 0 && texture->offsets[3] == 0) {
        return 1;
    }
    texture->stored = 1;
    for (i = 0; i < 4; i++) {
        width = texture->width >> i;
        height = texture->height >> i;
        if (texture->offsets[i] > left
            || (width != 0 && height > (left - texture->offsets[i]) / width)) {
            return half_life_bsp_reader_fail(
                reader, "a texture's picture runs past the end of its lump");
        }
        size = width * height;
        if (!half_life_bsp_reader_copy(
            reader, at + texture->offsets[i], size, &texture->pictures[i])) {
            return 0;
        }
        end = texture->offsets[i] + size;
    }
    if (left - end < 2 + 768 + 2) {
        return half_life_bsp_reader_fail(
            reader, "a texture's colours run past the end of its lump");
    }
    texture->colour_count = half_life_bsp_reader_uint16_at(at + end);
    memcpy(texture->colours, at + end + 2, 768);
    memcpy(texture->padding, at + end + 770, 2);
    return 1;
}

/* Reads the textures lump: the count, the places, then each record. */
static int half_life_bsp_reader_textures(
    HalfLifeBspReader *reader, HalfLifeBspFile *file)
{

    const HalfLifeBspLump *lump = half_life_bsp_reader_lump(
        file, HALF_LIFE_BSP_LUMP_TEXTURES);
    const unsigned char *at = reader->bytes + lump->place;
    unsigned long length = (unsigned long)lump->length;
    long count;
    long i;
    long place;

    reader->offset = (unsigned long)lump->place;
    if (length == 0) {
        return 1;
    }
    if (length < 4) {
        return half_life_bsp_reader_fail(
            reader, "the textures lump is shorter than its count");
    }
    count = half_life_bsp_reader_int32_at(at);
    if (count < 0 || (unsigned long)count > (length - 4) / 4) {
        return half_life_bsp_reader_fail(
            reader,
            "the texture count is negative or runs past the end of its lump");
    }
    file->texture_count = count;
    file->texture_places = (long *)half_life_bsp_reader_allocate(
        reader, count, sizeof *file->texture_places);
    file->textures = (HalfLifeBspTexture *)half_life_bsp_reader_allocate(
        reader, count, sizeof *file->textures);
    if (reader->fault != NULL) {
        return 0;
    }
    for (i = 0; i < count; i++) {
        place = half_life_bsp_reader_int32_at(at + 4 + 4 * i);
        file->texture_places[i] = place;
        if (place == -1) {
            continue;
        }
        if (place < 0 || (unsigned long)place > length) {
            reader->offset =
                (unsigned long)lump->place + 4 + 4 * (unsigned long)i;
            return half_life_bsp_reader_fail(
                reader, "a texture's place is past the end of its lump");
        }
        if (!half_life_bsp_reader_texture(
            reader,
            at,
            length,
            (unsigned long)lump->place,
            (unsigned long)place,
            &file->textures[i])) {
            return 0;
        }
    }
    return 1;
}

/* Reads every lump of records into its array. */
static int half_life_bsp_reader_lumps(
    HalfLifeBspReader *reader, HalfLifeBspFile *file)
{

    const unsigned char *at;
    const HalfLifeBspLump *lump;
    long i;
    int k;

    if (!half_life_bsp_reader_records(
        reader, file, HALF_LIFE_BSP_LUMP_PLANES, 20, &file->plane_count, &at)) {
        return 0;
    }
    file->planes = (HalfLifeBspPlane *)half_life_bsp_reader_allocate(
        reader, file->plane_count, sizeof *file->planes);
    if (reader->fault != NULL) {
        return 0;
    }
    for (i = 0; i < file->plane_count; i++, at += 20) {
        file->planes[i].normal = half_life_bsp_reader_vector_at(at);
        file->planes[i].distance = half_life_bsp_reader_float_at(at + 12);
        file->planes[i].type = half_life_bsp_reader_int32_at(at + 16);
    }
    if (reader->fault != NULL
        || !half_life_bsp_reader_textures(reader, file)
        || !half_life_bsp_reader_records(
            reader,
            file,
            HALF_LIFE_BSP_LUMP_VERTICES,
            12,
            &file->vertex_count,
            &at)) {
        return 0;
    }
    file->vertices = (HalfLifeBspVector *)half_life_bsp_reader_allocate(
        reader, file->vertex_count, sizeof *file->vertices);
    if (reader->fault != NULL) {
        return 0;
    }
    for (i = 0; i < file->vertex_count; i++, at += 12) {
        file->vertices[i] = half_life_bsp_reader_vector_at(at);
    }
    lump = half_life_bsp_reader_lump(file, HALF_LIFE_BSP_LUMP_VISIBILITY);
    file->visibility_length = lump->length;
    if (reader->fault != NULL
        || !half_life_bsp_reader_copy(
            reader,
            reader->bytes + lump->place,
            (unsigned long)lump->length,
            &file->visibility)
        || !half_life_bsp_reader_records(
            reader,
            file,
            HALF_LIFE_BSP_LUMP_NODES,
            24,
            &file->node_count,
            &at)) {
        return 0;
    }
    file->nodes = (HalfLifeBspNode *)half_life_bsp_reader_allocate(
        reader, file->node_count, sizeof *file->nodes);
    if (reader->fault != NULL) {
        return 0;
    }
    for (i = 0; i < file->node_count; i++, at += 24) {
        file->nodes[i].plane = half_life_bsp_reader_int32_at(at);
        file->nodes[i].children[0] = half_life_bsp_reader_int16_at(at + 4);
        file->nodes[i].children[1] = half_life_bsp_reader_int16_at(at + 6);
        for (k = 0; k < 3; k++) {
            file->nodes[i].mins[k] = half_life_bsp_reader_int16_at(
                at + 8 + 2 * k);
            file->nodes[i].maxs[k] = half_life_bsp_reader_int16_at(
                at + 14 + 2 * k);
        }
        file->nodes[i].first_face = half_life_bsp_reader_uint16_at(at + 20);
        file->nodes[i].face_count = half_life_bsp_reader_uint16_at(at + 22);
    }
    if (reader->fault != NULL
        || !half_life_bsp_reader_records(
            reader,
            file,
            HALF_LIFE_BSP_LUMP_TEXINFO,
            40,
            &file->texinfo_count,
            &at)) {
        return 0;
    }
    file->texinfos = (HalfLifeBspTexinfo *)half_life_bsp_reader_allocate(
        reader, file->texinfo_count, sizeof *file->texinfos);
    if (reader->fault != NULL) {
        return 0;
    }
    for (i = 0; i < file->texinfo_count; i++, at += 40) {
        for (k = 0; k < 4; k++) {
            file->texinfos[i].s[k] = half_life_bsp_reader_float_at(at + 4 * k);
            file->texinfos[i].t[k] = half_life_bsp_reader_float_at(
                at + 16 + 4 * k);
        }
        file->texinfos[i].texture = half_life_bsp_reader_int32_at(at + 32);
        file->texinfos[i].flags = half_life_bsp_reader_int32_at(at + 36);
    }
    if (reader->fault != NULL
        || !half_life_bsp_reader_records(
            reader,
            file,
            HALF_LIFE_BSP_LUMP_FACES,
            20,
            &file->face_count,
            &at)) {
        return 0;
    }
    file->faces = (HalfLifeBspFace *)half_life_bsp_reader_allocate(
        reader, file->face_count, sizeof *file->faces);
    if (reader->fault != NULL) {
        return 0;
    }
    for (i = 0; i < file->face_count; i++, at += 20) {
        file->faces[i].plane = half_life_bsp_reader_uint16_at(at);
        file->faces[i].side = half_life_bsp_reader_int16_at(at + 2);
        file->faces[i].first_edge = half_life_bsp_reader_int32_at(at + 4);
        file->faces[i].edge_count = half_life_bsp_reader_int16_at(at + 8);
        file->faces[i].texinfo = half_life_bsp_reader_int16_at(at + 10);
        memcpy(file->faces[i].styles, at + 12, 4);
        file->faces[i].light_place = half_life_bsp_reader_int32_at(at + 16);
    }
    lump = half_life_bsp_reader_lump(file, HALF_LIFE_BSP_LUMP_LIGHTING);
    file->lighting_length = lump->length;
    if (reader->fault != NULL
        || !half_life_bsp_reader_copy(
            reader,
            reader->bytes + lump->place,
            (unsigned long)lump->length,
            &file->lighting)
        || !half_life_bsp_reader_records(
            reader,
            file,
            HALF_LIFE_BSP_LUMP_CLIPNODES,
            8,
            &file->clipnode_count,
            &at)) {
        return 0;
    }
    file->clipnodes = (HalfLifeBspClipnode *)half_life_bsp_reader_allocate(
        reader, file->clipnode_count, sizeof *file->clipnodes);
    if (reader->fault != NULL) {
        return 0;
    }
    for (i = 0; i < file->clipnode_count; i++, at += 8) {
        file->clipnodes[i].plane = half_life_bsp_reader_int32_at(at);
        file->clipnodes[i].children[0] = half_life_bsp_reader_int16_at(at + 4);
        file->clipnodes[i].children[1] = half_life_bsp_reader_int16_at(at + 6);
    }
    if (reader->fault != NULL
        || !half_life_bsp_reader_records(
            reader,
            file,
            HALF_LIFE_BSP_LUMP_LEAVES,
            28,
            &file->leaf_count,
            &at)) {
        return 0;
    }
    file->leaves = (HalfLifeBspLeaf *)half_life_bsp_reader_allocate(
        reader, file->leaf_count, sizeof *file->leaves);
    if (reader->fault != NULL) {
        return 0;
    }
    for (i = 0; i < file->leaf_count; i++, at += 28) {
        file->leaves[i].contents = half_life_bsp_reader_int32_at(at);
        file->leaves[i].visibility_place = half_life_bsp_reader_int32_at(
            at + 4);
        for (k = 0; k < 3; k++) {
            file->leaves[i].mins[k] = half_life_bsp_reader_int16_at(
                at + 8 + 2 * k);
            file->leaves[i].maxs[k] = half_life_bsp_reader_int16_at(
                at + 14 + 2 * k);
        }
        file->leaves[i].first_marksurface = half_life_bsp_reader_uint16_at(
            at + 20);
        file->leaves[i].marksurface_count = half_life_bsp_reader_uint16_at(
            at + 22);
        memcpy(file->leaves[i].ambient, at + 24, 4);
    }
    if (reader->fault != NULL
        || !half_life_bsp_reader_records(
            reader,
            file,
            HALF_LIFE_BSP_LUMP_MARKSURFACES,
            2,
            &file->marksurface_count,
            &at)) {
        return 0;
    }
    file->marksurfaces = (unsigned int *)half_life_bsp_reader_allocate(
        reader, file->marksurface_count, sizeof *file->marksurfaces);
    if (reader->fault != NULL) {
        return 0;
    }
    for (i = 0; i < file->marksurface_count; i++, at += 2) {
        file->marksurfaces[i] = half_life_bsp_reader_uint16_at(at);
    }
    if (reader->fault != NULL
        || !half_life_bsp_reader_records(
            reader,
            file,
            HALF_LIFE_BSP_LUMP_EDGES,
            4,
            &file->edge_count,
            &at)) {
        return 0;
    }
    file->edges = (HalfLifeBspEdge *)half_life_bsp_reader_allocate(
        reader, file->edge_count, sizeof *file->edges);
    if (reader->fault != NULL) {
        return 0;
    }
    for (i = 0; i < file->edge_count; i++, at += 4) {
        file->edges[i].vertices[0] = half_life_bsp_reader_uint16_at(at);
        file->edges[i].vertices[1] = half_life_bsp_reader_uint16_at(at + 2);
    }
    if (reader->fault != NULL
        || !half_life_bsp_reader_records(
            reader,
            file,
            HALF_LIFE_BSP_LUMP_SURFEDGES,
            4,
            &file->surfedge_count,
            &at)) {
        return 0;
    }
    file->surfedges = (long *)half_life_bsp_reader_allocate(
        reader, file->surfedge_count, sizeof *file->surfedges);
    if (reader->fault != NULL) {
        return 0;
    }
    for (i = 0; i < file->surfedge_count; i++, at += 4) {
        file->surfedges[i] = half_life_bsp_reader_int32_at(at);
    }
    if (reader->fault != NULL
        || !half_life_bsp_reader_records(
            reader,
            file,
            HALF_LIFE_BSP_LUMP_MODELS,
            64,
            &file->model_count,
            &at)) {
        return 0;
    }
    file->models = (HalfLifeBspModel *)half_life_bsp_reader_allocate(
        reader, file->model_count, sizeof *file->models);
    if (reader->fault != NULL) {
        return 0;
    }
    for (i = 0; i < file->model_count; i++, at += 64) {
        file->models[i].mins = half_life_bsp_reader_vector_at(at);
        file->models[i].maxs = half_life_bsp_reader_vector_at(at + 12);
        file->models[i].origin = half_life_bsp_reader_vector_at(at + 24);
        for (k = 0; k < 4; k++) {
            file->models[i].headnodes[k] = half_life_bsp_reader_int32_at(
                at + 36 + 4 * k);
        }
        file->models[i].visible_leaves = half_life_bsp_reader_int32_at(at + 52);
        file->models[i].first_face = half_life_bsp_reader_int32_at(at + 56);
        file->models[i].face_count = half_life_bsp_reader_int32_at(at + 60);
    }
    return reader->fault == NULL;
}

/* Returns 1 when `first` and `count` name a run inside `total`
   records. */
static int half_life_bsp_reader_run_fits(long first, long count, long total)
{
    return first >= 0 && count >= 0 && first <= total && count <= total - first;
}

/* Returns 1 when a tree child of 0 or more is below `nodes`, and a
   child c below 0 names a leaf -(c + 1) below `leaves`. */
static int half_life_bsp_reader_child_fits(long child, long nodes, long leaves)
{
    if (child >= 0) {
        return child < nodes;
    }
    return -(child + 1) < leaves;
}

/* Fails at record `index` of lump `number`, `size` bytes a record. */
static int half_life_bsp_reader_fail_record(
    HalfLifeBspReader *reader,
    const HalfLifeBspFile *file,
    int number,
    long index,
    unsigned long size,
    const char *fault)
{
    return half_life_bsp_reader_fail_at(
        reader,
        (unsigned long)half_life_bsp_reader_lump(
            file, number)->place + (unsigned long)index * size,
        fault);
}

/* Gives the vertex a face's corner starts from: for each surfedge, the
   first vertex of its edge, or the second when the surfedge is
   negative. The surfedge and edge are known to fit. */
static long half_life_bsp_reader_corner(
    const HalfLifeBspFile *file, long surfedge)
{

    long edge = file->surfedges[surfedge];

    if (edge >= 0) {
        return (long)file->edges[edge].vertices[0];
    }
    return (long)file->edges[-edge].vertices[1];
}

/* Works out the size of a face's light-maps, as `half_life_bsp_light_map_size`
   says, for a face whose surfedges, edges, vertices and texinfo are
   known to fit. */
static int half_life_bsp_reader_light_map_size(
    const HalfLifeBspFile *file,
    const HalfLifeBspFace *face,
    long *width,
    long *height)
{

    const HalfLifeBspTexinfo *texinfo = &file->texinfos[face->texinfo];
    const HalfLifeBspVector *vertex;
    float lowest[2] = {1e30f, 1e30f};
    float highest[2] = {-1e30f, -1e30f};
    double exact;
    float value;
    double size[2];
    long i;
    int axis;

    for (i = 0; i < face->edge_count; i++) {
        vertex = &file->vertices[half_life_bsp_reader_corner(
            file, face->first_edge + i)];
        for (axis = 0; axis < 2; axis++) {
            const float *v = axis == 0 ? texinfo->s : texinfo->t;
            exact = (double)vertex->x * (double)v[0]
                + (double)vertex->y * (double)v[1]
                + (double)vertex->z * (double)v[2] + (double)v[3];
            /* Written so that NaN fails too; a value past FLT_MAX has no
               float to round to. */
            if (!(exact >= -(double)FLT_MAX && exact <= (double)FLT_MAX)) {
                return 0;
            }
            value = (float)exact;
            if (value < lowest[axis]) {
                lowest[axis] = value;
            }
            if (value > highest[axis]) {
                highest[axis] = value;
            }
        }
    }
    for (axis = 0; axis < 2; axis++) {
        size[axis] = ceil((double)(highest[axis] / 16.0f))
            - floor((double)(lowest[axis] / 16.0f)) + 1.0;
        /* Written so that NaN and infinity fail too. */
        if (!(size[axis] >= 1 && size[axis] <= 65536)) {
            return 0;
        }
    }
    *width = (long)size[0];
    *height = (long)size[1];
    return 1;
}

/* Checks that a leaf's visibility row decompresses inside the
   visibility lump. */
static int half_life_bsp_reader_row_fits(
    const HalfLifeBspFile *file, long place, long row_length)
{

    unsigned long at = (unsigned long)place;
    unsigned long length = (unsigned long)file->visibility_length;
    long filled = 0;

    while (filled < row_length) {
        if (at >= length) {
            return 0;
        }
        if (file->visibility[at] != 0) {
            filled++;
            at++;
        } else {
            if (at + 1 >= length) {
                return 0;
            }
            filled += file->visibility[at + 1];
            at += 2;
        }
    }
    return 1;
}

/* Checks every index and run of records against the lump it points
   into, every face's light-maps against the lighting lump, and every
   leaf's visibility row against the visibility lump. */
static int half_life_bsp_reader_check(
    HalfLifeBspReader *reader, const HalfLifeBspFile *file)
{

    long i;
    int k;
    long width = 0;
    long height = 0;
    long styles;
    long row_length;
    double needed;

    for (i = 0; i < file->node_count; i++) {
        const HalfLifeBspNode *node = &file->nodes[i];
        if (node->plane < 0 || node->plane >= file->plane_count
            || !half_life_bsp_reader_child_fits(
                node->children[0], file->node_count, file->leaf_count)
            || !half_life_bsp_reader_child_fits(
                node->children[1], file->node_count, file->leaf_count)
            || !half_life_bsp_reader_run_fits(
                (long)node->first_face,
                (long)node->face_count,
                file->face_count)) {
            return half_life_bsp_reader_fail_record(
                reader,
                file,
                HALF_LIFE_BSP_LUMP_NODES,
                i,
                24,
                "a node points past the end of a lump");
        }
    }
    for (i = 0; i < file->texinfo_count; i++) {
        if (file->texinfos[i].texture < 0
            || file->texinfos[i].texture >= file->texture_count) {
            return half_life_bsp_reader_fail_record(
                reader,
                file,
                HALF_LIFE_BSP_LUMP_TEXINFO,
                i,
                40,
                "a texinfo's texture is past the end of the textures");
        }
    }
    for (i = 0; i < file->surfedge_count; i++) {
        if (file->surfedges[i] <= -file->edge_count
            || file->surfedges[i] >= file->edge_count) {
            return half_life_bsp_reader_fail_record(
                reader,
                file,
                HALF_LIFE_BSP_LUMP_SURFEDGES,
                i,
                4,
                "a surfedge's edge is past the end of the edges");
        }
    }
    for (i = 0; i < file->edge_count; i++) {
        if ((long)file->edges[i].vertices[0] >= file->vertex_count
            || (long)file->edges[i].vertices[1] >= file->vertex_count) {
            return half_life_bsp_reader_fail_record(
                reader,
                file,
                HALF_LIFE_BSP_LUMP_EDGES,
                i,
                4,
                "an edge's vertex is past the end of the vertices");
        }
    }
    for (i = 0; i < file->face_count; i++) {
        const HalfLifeBspFace *face = &file->faces[i];
        if ((long)face->plane >= file->plane_count
            || !half_life_bsp_reader_run_fits(
                face->first_edge, (long)face->edge_count, file->surfedge_count)
            || face->texinfo < 0 || face->texinfo >= file->texinfo_count) {
            return half_life_bsp_reader_fail_record(
                reader,
                file,
                HALF_LIFE_BSP_LUMP_FACES,
                i,
                20,
                "a face points past the end of a lump");
        }
        /* In a map with no lighting, no face has light-maps, whatever
           its place and styles say. */
        if (face->light_place == -1 || file->lighting_length == 0) {
            continue;
        }
        for (styles = 0; styles < 4 && face->styles[styles] != 255; styles++) {
        }
        if (face->light_place < 0 || face->light_place > file->lighting_length
            || (styles != 0 && face->edge_count == 0)
            || (styles != 0
                && !half_life_bsp_reader_light_map_size(
                    file, face, &width, &height))) {
            return half_life_bsp_reader_fail_record(
                reader,
                file,
                HALF_LIFE_BSP_LUMP_FACES,
                i,
                20,
                "a face's light-maps run past the end of the lighting");
        }
        if (styles != 0) {
            needed = (double)width * (double)height * 3.0 * (double)styles;
            if (needed > (double)(file->lighting_length - face->light_place)) {
                return half_life_bsp_reader_fail_record(
                    reader,
                    file,
                    HALF_LIFE_BSP_LUMP_FACES,
                    i,
                    20,
                    "a face's light-maps run past the end of the lighting");
            }
        }
    }
    for (i = 0; i < file->clipnode_count; i++) {
        const HalfLifeBspClipnode *clipnode = &file->clipnodes[i];
        if (clipnode->plane < 0 || clipnode->plane >= file->plane_count
            || clipnode->children[0] >= file->clipnode_count
            || clipnode->children[1] >= file->clipnode_count) {
            return half_life_bsp_reader_fail_record(
                reader,
                file,
                HALF_LIFE_BSP_LUMP_CLIPNODES,
                i,
                8,
                "a clipnode points past the end of a lump");
        }
    }
    for (i = 0; i < file->marksurface_count; i++) {
        if ((long)file->marksurfaces[i] >= file->face_count) {
            return half_life_bsp_reader_fail_record(
                reader,
                file,
                HALF_LIFE_BSP_LUMP_MARKSURFACES,
                i,
                2,
                "a marksurface's face is past the end of the faces");
        }
    }
    for (i = 0; i < file->model_count; i++) {
        const HalfLifeBspModel *model = &file->models[i];
        int fits = half_life_bsp_reader_child_fits(
            model->headnodes[0], file->node_count, file->leaf_count)
            && half_life_bsp_reader_run_fits(
                model->first_face, model->face_count, file->face_count);
        for (k = 1; k < 4; k++) {
            fits = fits && model->headnodes[k] <= file->clipnode_count;
        }
        if (!fits) {
            return half_life_bsp_reader_fail_record(
                reader,
                file,
                HALF_LIFE_BSP_LUMP_MODELS,
                i,
                64,
                "a model points past the end of a lump");
        }
    }
    if (file->model_count != 0
        && (file->models[0].visible_leaves < 0
            || file->models[0].visible_leaves
                > (file->leaf_count > 0 ? file->leaf_count - 1 : 0))) {
        return half_life_bsp_reader_fail_record(
            reader,
            file,
            HALF_LIFE_BSP_LUMP_MODELS,
            0,
            64,
            "the world's visible leaves are more than its leaves");
    }
    row_length = half_life_bsp_visibility_row_length(file);
    for (i = 0; i < file->leaf_count; i++) {
        const HalfLifeBspLeaf *leaf = &file->leaves[i];
        if (!half_life_bsp_reader_run_fits(
            (long)leaf->first_marksurface,
            (long)leaf->marksurface_count,
            file->marksurface_count)) {
            return half_life_bsp_reader_fail_record(
                reader,
                file,
                HALF_LIFE_BSP_LUMP_LEAVES,
                i,
                28,
                "a leaf's marksurfaces run past the end of their lump");
        }
        if (i == 0 || file->model_count == 0
            || i > file->models[0].visible_leaves
            || leaf->visibility_place == -1 || file->visibility_length == 0) {
            continue;
        }
        if (leaf->visibility_place < 0
            || !half_life_bsp_reader_row_fits(
                file, leaf->visibility_place, row_length)) {
            return half_life_bsp_reader_fail_record(
                reader,
                file,
                HALF_LIFE_BSP_LUMP_LEAVES,
                i,
                28,
                "a leaf's visibility row runs past the end of its lump");
        }
    }
    return 1;
}

/* Reads the header, works out its order, then reads and checks every
   lump. When the first two lumps are both empty, the order makes no
   difference, and the standard one is taken. */
static int half_life_bsp_reader_file(
    HalfLifeBspReader *reader, HalfLifeBspFile *file)
{
    if (!half_life_bsp_reader_header(reader, &file->header)) {
        return 0;
    }
    if ((file->header.lumps[0].length != 0
            || file->header.lumps[1].length != 0)
        && !half_life_bsp_reader_looks_like_entities(
        reader, &file->header.lumps[0])) {
        if (half_life_bsp_reader_looks_like_entities(
            reader, &file->header.lumps[1])
            && file->header.lumps[0].length % 20 == 0) {
            file->lumps_swapped = 1;
        } else {
            reader->offset = 4;
            return half_life_bsp_reader_fail(
                reader, "neither of the first two lumps holds the entities");
        }
    }
    return half_life_bsp_reader_entities(reader, file)
        && half_life_bsp_reader_lumps(reader, file)
        && half_life_bsp_reader_check(reader, file);
}

HalfLifeBspFile *half_life_bsp_read(
    const unsigned char *bytes,
    unsigned long length,
    HalfLifeBspProblem *problem)
{

    HalfLifeBspReader reader;
    HalfLifeBspFile *file;

    reader.bytes = bytes;
    reader.length = length;
    reader.offset = 0;
    reader.fault = NULL;
    reader.fault_offset = 0;
    file = (HalfLifeBspFile *)calloc(1, sizeof *file);
    if (file == NULL) {
        half_life_bsp_reader_fail(&reader, "out of memory");
    } else if (!half_life_bsp_reader_file(&reader, file)) {
        half_life_bsp_free(file);
        file = NULL;
    }
    if (file == NULL && problem != NULL) {
        problem->fault = reader.fault;
        problem->offset = reader.fault_offset;
    }
    return file;
}

int half_life_bsp_light_map_size(
    const HalfLifeBspFile *file, long face, long *width, long *height)
{
    if (face < 0 || face >= file->face_count
        || file->faces[face].edge_count == 0) {
        return 0;
    }
    return half_life_bsp_reader_light_map_size(
        file, &file->faces[face], width, height);
}

long half_life_bsp_visibility_row_length(const HalfLifeBspFile *file)
{
    if (file->model_count == 0) {
        return 0;
    }
    return (file->models[0].visible_leaves + 7) / 8;
}

int half_life_bsp_visibility_row(
    const HalfLifeBspFile *file, long leaf, unsigned char *row)
{

    long row_length = half_life_bsp_visibility_row_length(file);
    long filled = 0;
    long run;
    unsigned long at;

    if (leaf <= 0 || leaf >= file->leaf_count || file->model_count == 0
        || leaf > file->models[0].visible_leaves
        || file->leaves[leaf].visibility_place == -1
        || file->visibility_length == 0) {
        return 0;
    }
    at = (unsigned long)file->leaves[leaf].visibility_place;
    while (filled < row_length) {
        if (file->visibility[at] != 0) {
            row[filled++] = file->visibility[at++];
        } else {
            run = file->visibility[at + 1];
            if (run > row_length - filled) {
                run = row_length - filled;
            }
            memset(row + filled, 0, (size_t)run);
            filled += run;
            at += 2;
        }
    }
    return 1;
}

void half_life_bsp_free(HalfLifeBspFile *file)
{

    long i;
    int k;

    if (file == NULL) {
        return;
    }
    free(file->entities);
    free(file->planes);
    free(file->texture_places);
    if (file->textures != NULL) {
        for (i = 0; i < file->texture_count; i++) {
            for (k = 0; k < 4; k++) {
                free(file->textures[i].pictures[k]);
            }
        }
        free(file->textures);
    }
    free(file->vertices);
    free(file->visibility);
    free(file->nodes);
    free(file->texinfos);
    free(file->faces);
    free(file->lighting);
    free(file->clipnodes);
    free(file->leaves);
    free(file->marksurfaces);
    free(file->edges);
    free(file->surfedges);
    free(file->models);
    free(file);
}

#endif /* HALF_LIFE_BSP_READER_IMPLEMENTATION */
