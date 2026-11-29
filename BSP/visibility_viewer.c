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

/* visibility_viewer.c: a viewer that shows, live, which faces of a
   Half-Life `.bsp` map, version 30, or a Quake one, version 29, the
   engine draws from where the camera is. It is a prototype for Windows
   only, with no tests.

   Each frame the viewer finds the leaf the camera is in, decompresses
   that leaf's row of the visibility lump, and marks the faces of every
   leaf the row names. By default it draws those faces solid, textured
   and lit, outlines the camera's leaf in yellow, and shows the box of
   every visible leaf; faces the engine would not draw are left out.
   Brush entities count as drawn when their box touches a visible leaf,
   as in the game. A leaf with no visibility row, such as the solid leaf
   outside the map, sees every leaf, as in the game.

   It reads the map with `half_life_bsp_reader.h` or
   `quake_bsp_reader.h`, and the WAD files with `wad3_reader.h`, all in
   this folder, and draws with Win32 and OpenGL 1.1, which Windows has
   built in. It is C89. To build it with
   MSYS2's UCRT64 GCC, run this in this folder:

       gcc -std=c89 -pedantic -O2 -o visibility_viewer.exe
           visibility_viewer.c -lopengl32 -lgdi32 -luser32

   all on one line. The program runs outside MSYS2. Give it one map, and
   optionally the window's size, the camera, and folders to look for
   WAD files, or Quake's palette, in:

       visibility_viewer.exe MAP_PATH [--size WIDTH HEIGHT]
           [--camera X Y Z I J K] [WAD_FOLDER ...]

   all on one line. Replace `MAP_PATH` with the path of a `.bsp` file,
   and each `WAD_FOLDER` with a folder that holds WAD files. `WIDTH` and
   `HEIGHT` are the sides of the drawing area in pixels, 1,280 by 800
   when left out. `X Y Z` is where the camera starts and `I J K` the
   direction it looks, of any length. Without `--camera`, the camera
   starts at the first `info_player_start`, or else at a deathmatch,
   counter-terrorist or terrorist spawn point, or else in the middle of
   the map, looking along x. C prints both options, so that a run
   started with them draws exactly the same picture again, for
   comparing screenshots of a map before and after a change. The camera
   flies freely through walls. These are the controls:

       Space               show or hide the panel of controls
       left button, held   look around with the mouse
       W, A, S, D          fly forward, left, back and right
       E                   fly up
       Q or Ctrl           fly down
       C                   print `--size` and `--camera` options for
                           this view to the console
       Shift, held         fly 3 times as fast
       mouse wheel         change the speed, by 1.25 times a notch, 54
                           to 4,657 units a second
       L                   lock the drawn set to the current leaf, or
                           unlock it, as Source's `r_lockpvs` does
       V                   turn visibility off, to draw every face
       O                   draw the drawn faces solid or outlined
       T                   draw the solid faces textured or not
       M                   light the solid faces with their
                           light-maps, or draw them at full brightness
       K                   draw what the game does not draw, solid,
                           see-through or not at all: faces with tool
                           textures, such as triggers and clips,
                           brush entities the game hides, and boxes
                           where models and sprites go
       F                   draw the other faces not at all, as
                           wireframe, or faded
       X                   show the other faces through walls or not
       B                   outline every visible leaf and the
                           camera's leaf, the camera's leaf alone,
                           or nothing, to see only the map
       Escape              quit

   The readout at the top, and the window title, show the camera's
   leaf, whether the set is locked and to which leaf, and how many
   leaves and faces are drawn. The panel below the readout lists the
   controls and what each is set to; it is shown at the start. When the
   set is locked, the locked leaf is outlined in magenta, with a magenta
   cross where the camera was. What the game does not draw starts
   see-through, so that triggers, clips and invisible walls do not hide
   the map.

   A texture's pictures come from the map when it holds them. Otherwise
   they come from the WAD files that the world's `wad` key names, in the
   order it names them, as in the game: the first that holds a texture
   of that name, in any case, gives it. The viewer looks for each WAD
   file at the path the key gives, then by its file name in the map's
   folder, in the folder above that, and in each `WAD_FOLDER` in turn.
   A face whose texture is found nowhere is drawn as if textures were
   off. The console says how many WAD files and textures were found.

   A Quake map holds its textures' pictures but not their colours,
   which are in the game's palette, `gfx/palette.lmp`. The viewer looks
   for it in the map's folder and the six folders above it, then in
   each `WAD_FOLDER`, and in the `id1` folder of each: loose, or in
   `pak0.pak` to `pak9.pak`. So for a map outside the game's folders,
   give Quake's folder as a `WAD_FOLDER`. Without the palette, faces
   are drawn as if textures were off, and the console says so. Quake's
   light-maps are grey. The viewer cannot open a map inside a PAK file;
   take it out first.

   Leaf outlines are the leaves' boxes from the file, which are rounded
   outwards, not the leaves' true shapes. Light-maps use style 0 only.
   Textures are not animated, and sky faces are drawn plain blue. Brush
   entities with an `origin` are drawn where it puts them, but not
   rotated. A brush entity's `rendermode` and `renderamt` are honoured
   as the game reads them: one with a see-through mode and an amount of
   0, often an invisible wall around a model, is drawn as K says, and
   one with a larger amount is drawn see-through or added on, unlit.
   Models and sprites are not drawn; an orange box marks the origin of
   each entity that places one from a file of its own. */

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <GL/gl.h>

#define HALF_LIFE_BSP_READER_IMPLEMENTATION
#include "half_life_bsp_reader.h"
#define QUAKE_BSP_READER_IMPLEMENTATION
#include "quake_bsp_reader.h"
#define WAD3_READER_IMPLEMENTATION
#include "wad3_reader.h"

#include <ctype.h>
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The map as the viewer holds it

   The compiled map read by the reference reader, each face turned into
   a fan of points with texture and light-map coordinates, the
   light-maps packed into one picture, each texture turned into a
   picture of red, green, blue and alpha, and the visibility worked out
   for one leaf at a time. Call `world_load` with a path, then
   `world_find_leaf` and `world_see_from` once a frame, and `world_free`
   at the end. Nothing in this part touches OpenGL. */

/* How a face is coloured when it is drawn solid. */
typedef enum WorldFaceKind {
    /* A face with a light-map in the packed picture. */
    WORLD_FACE_LIT,
    /* A face with no light-map, shaded by the way it faces. */
    WORLD_FACE_UNLIT,
    /* A face with a texture whose name starts with `sky`. */
    WORLD_FACE_SKY
} WorldFaceKind;

/* One face, ready to draw as a triangle fan. */
typedef struct WorldFace {
    /* The first of its points in `World.points`. */
    long first_point;
    /* How many points it has, 3 or more. */
    long point_count;
    /* The model it belongs to: 0 for the world, or a brush entity. */
    long model;
    /* Its texture in `World.textures`, or -1 when it is a sky face or
       its texture has no picture. */
    long texture;
    /* The grey it is drawn in when it is not lit, 0 to 1. */
    float shade;
    WorldFaceKind kind;
    /* 1 when its texture is a tool texture, which marks a brush for the
       compiler or the game, such as a trigger or a clip, and is not
       meant to be seen. */
    int tool;
    /* Its model's `World.model_opacity` and `World.model_additive`. */
    float opacity;
    int additive;
} WorldFace;

/* One point of a face: where it is, where it falls on its texture, in
   texture widths and heights from the texture's corner, and where it
   falls in the packed light-map picture, from 0 to 1 each way. */
typedef struct WorldPoint {
    float position[3];
    float texture[2];
    float light[2];
} WorldPoint;

/* One texture's full-size picture, ready to draw: `width` by `height`
   pixels of red, green, blue and alpha, rows from the top. Each side is
   a power of two, which OpenGL 1.1 needs, so the texture's own picture
   is stretched to fit. A pixel is transparent only in a texture whose
   name starts with `{`, where colour 255 is see-through, as in the
   game. `pixels` is NULL when the texture was found nowhere. */
typedef struct WorldTexture {
    unsigned char *pixels;
    long width;
    long height;
} WorldTexture;

/* The map and what the viewer has worked out from it. */
typedef struct World {
    HalfLifeBspFile *file;
    /* 1 when the map is Quake's, and `file` the viewer's copy of it,
       freed with `free_quake_copy`. */
    int quake;
    /* For a Quake map, 1 when the game's palette was found; without
       it, no texture has a picture. */
    int palette_found;

    /* One entry for each face of the file, by the file's numbering. */
    WorldFace *faces;
    /* The points of every face, in order. */
    WorldPoint *points;
    long point_count;

    /* The packed light-maps: `light_side` by `light_side` pixels of
       red, green and blue, rows from the top. NULL when the map has
       no lighting. */
    unsigned char *light_pixels;
    long light_side;

    /* One entry for each texture of the file, by the file's
       numbering. */
    WorldTexture *textures;
    /* Every face number once, faces of the same texture together, so
       that drawing changes texture as few times as it can. */
    long *face_order;
    /* How many textures have a record, and how many of them have a
       picture. */
    long texture_count;
    long textures_found;
    /* How many WAD files the world's `wad` key names, and how many of
       them were found and read. */
    long wads_named;
    long wads_found;

    /* How far each model is moved, three floats each: a brush
       entity's `origin`, or nothing for model 0. Points are already
       moved. */
    float *model_offsets;

    /* How each model is drawn, from its brush entity's `rendermode` and
       `renderamt` as the game reads them: `model_opacity` is 1 for a
       model drawn solid, 0 for one the game does not draw, and between
       for one drawn see-through; `model_additive` is 1 for one whose
       colours are added to what is behind it. Model 0 is solid. */
    float *model_opacity;
    unsigned char *model_additive;

    /* Where each entity that places a model or a sprite from its own
       file is, such as a `cycler_sprite` with a `.mdl` file: three
       floats each, its `origin`, and the leaf that holds it.
       `marker_count` of each; both NULL when there are none. */
    float *markers;
    long *marker_leaves;
    long marker_count;

    /* For each brush entity's model, the leaves its box touches:
       model m's leaves are `model_leaf_count[m]` entries of
       `model_leaves` from `model_leaf_first[m]`. Model 0 has none. */
    long *model_leaves;
    long *model_leaf_first;
    long *model_leaf_count;

    /* Where the game puts the player first, at eye height. */
    float start[3];

    /* The decompressed row for the leaf last seen from. */
    unsigned char *row;
    /* 1 for each leaf seen from the leaf last given to
       `world_see_from`, by leaf number. */
    unsigned char *leaf_visible;
    /* 1 for each face drawn from that leaf, by face number. */
    unsigned char *face_visible;
    /* How many leaves and faces are marked in the two arrays. */
    long visible_leaf_count;
    long visible_face_count;
    /* 1 when the leaf had no row, so every leaf counts as seen, as
       the game does from inside a wall or in a map with no
       visibility. */
    int everything_visible;
} World;

/* The room a message from `world_load` needs, in bytes. */
#define WORLD_MESSAGE_ROOM 1024

/* Reads the map at `path` and builds everything above, looking for WAD
   files, or a Quake map's palette, in the `folder_count` folders of
   `folders` after the places the game would look. Returns 1, or 0 with
   a sentence in `message`, which has WORLD_MESSAGE_ROOM bytes, saying
   why. On failure the world holds nothing to free. */
static int world_load(
    World *world,
    const char *path,
    char *const *folders,
    int folder_count,
    char *message);

/* Frees everything the world holds. Safe on a zeroed world. */
static void world_free(World *world);

/* Returns the number of the leaf of the world's drawing tree that
   holds `point`. Leaf 0 is the shared solid leaf. */
static long world_find_leaf(const World *world, const float point[3]);

/* Works out which leaves and faces can be seen from `leaf`, filling
   `leaf_visible`, `face_visible` and the counts. */
static void world_see_from(World *world, long leaf);

/* The player's eye is this far above the origin a spawn point gives,
   in map units, as in Half-Life's `VEC_VIEW`. */
#define EYE_HEIGHT 28.0f

/* One light-map sample covers this many texture units each way. */
#define LIGHT_SAMPLE_UNITS 16.0f

/* The largest side the packed light-map picture may have, in pixels.
   OpenGL drivers since about 2010 take at least this. */
#define LIGHT_SIDE_LIMIT 8192L

/* The largest side a texture's picture may have, in pixels; a texture
   with a larger side is drawn as if it had no picture. Shipped textures
   have sides of 512 pixels at most. */
#define TEXTURE_SIDE_LIMIT 4096L

/* The most WAD files the world's `wad` key may name; any after these
   are not read. */
#define WAD_LIMIT 64

/* The room for one value in the entity text, and for one path, in
   bytes. A `wad` key that names many WAD files is the longest value. */
#define VALUE_ROOM 4096
#define PATH_ROOM 1024

/* Allocates `count` items of `size` bytes, zeroed, or stops the
   program when memory runs out; the viewer cannot carry on without. */
static void *allocate(size_t count, size_t size) {

    void *memory = calloc(count == 0 ? 1 : count, size == 0 ? 1 : size);

    if (memory == NULL) {
        fprintf(stderr, "visibility_viewer: out of memory\n");
        exit(EXIT_FAILURE);
    }
    return memory;
}

/* Reads the whole file at `path` into memory. Returns the bytes, to be
   freed by the caller, or NULL when the file cannot be read. */
static unsigned char *read_whole_file(const char *path, unsigned long *length) {

    FILE *stream = fopen(path, "rb");
    unsigned char *bytes;
    long end;

    if (stream == NULL) {
        return NULL;
    }
    if (fseek(stream, 0, SEEK_END) != 0 || (end = ftell(stream)) < 0 ||
        fseek(stream, 0, SEEK_SET) != 0) {
        fclose(stream);
        return NULL;
    }
    bytes = allocate((size_t)end, 1);
    if (fread(bytes, 1, (size_t)end, stream) != (size_t)end) {
        free(bytes);
        fclose(stream);
        return NULL;
    }
    fclose(stream);
    *length = (unsigned long)end;
    return bytes;
}

/* Gives the vertex number at corner `index` of the surfedges. */
static unsigned int corner(const HalfLifeBspFile *file, long index) {

    long surfedge = file->surfedges[index];

    if (surfedge >= 0) {
        return file->edges[surfedge].vertices[0];
    }
    return file->edges[-surfedge].vertices[1];
}

/* Gives where corner `index` of face `face` falls along its texture's
   two axes, in texture units. It works from the file's vertex, not the
   moved point, so that the light-map's lowest sample is the one the
   game finds. */
static void texture_units(
    const HalfLifeBspFile *file, long face, long index, float units[2]) {

    const HalfLifeBspFace *record = &file->faces[face];
    const HalfLifeBspTexinfo *texinfo = &file->texinfos[record->texinfo];
    const HalfLifeBspVector *vertex =
        &file->vertices[corner(file, record->first_edge + index)];

    units[0] = vertex->x * texinfo->s[0] + vertex->y * texinfo->s[1] +
               vertex->z * texinfo->s[2] + texinfo->s[3];
    units[1] = vertex->x * texinfo->t[0] + vertex->y * texinfo->t[1] +
               vertex->z * texinfo->t[2] + texinfo->t[3];
}

/* Says whether the texture of `texinfo` is named like a sky. */
static int is_sky(const HalfLifeBspFile *file, long texinfo) {

    long texture = file->texinfos[texinfo].texture;
    const char *name;

    if (texture < 0 || texture >= file->texture_count ||
        !file->textures[texture].has_record) {
        return 0;
    }
    name = file->textures[texture].name;
    return tolower((unsigned char)name[0]) == 's' &&
           tolower((unsigned char)name[1]) == 'k' &&
           tolower((unsigned char)name[2]) == 'y';
}

/* Says whether the texture names `a` and `b` are the same, in any case.
   Each ends at its first zero byte or after 16 bytes. */
static int same_texture_name(const char *a, const char *b) {

    int i;

    for (i = 0; i < 16; i++) {
        if (tolower((unsigned char)a[i]) != tolower((unsigned char)b[i])) {
            return 0;
        }
        if (a[i] == '\0') {
            return 1;
        }
    }
    return 1;
}

/* Says whether the texture of `texinfo` is a tool texture: one of the
   names that the compilers and the game give a meaning of their own,
   in any case. Most leave no face in a compiled map; those that do,
   such as `aaatrigger` on a trigger's brush, are on brush entities
   that the game does not draw. */
static int is_tool(const HalfLifeBspFile *file, long texinfo) {

    static const char *const names[] = {
        "aaatrigger", "bevel", "bevelbrush", "black_hole", "clip",
        "clipbevel", "cliphull1", "cliphull2", "cliphull3", "contentempty",
        "contentwater", "hint", "noclip", "null", "origin", "skip",
        "solidhint", "splitface", "trigger"
    };
    long texture = file->texinfos[texinfo].texture;
    size_t i;

    if (texture < 0 || texture >= file->texture_count ||
        !file->textures[texture].has_record) {
        return 0;
    }
    for (i = 0; i < sizeof names / sizeof names[0]; i++) {
        if (same_texture_name(file->textures[texture].name, names[i])) {
            return 1;
        }
    }
    return 0;
}

/* Where one face's light-map goes in the packed picture, and how its
   texture coordinates map onto it. */
typedef struct LightPlacement {
    long x;
    long y;
    long width;
    long height;
    float lowest[2];
} LightPlacement;

/* Packing the light-maps

   Every face's light-map, style 0 only, goes into one square picture so
   that the whole map draws with one OpenGL texture. Each light-map gets
   a border of one pixel copied from its edge, so that linear filtering
   never blends in a neighbour. Placement is by shelves: left to right
   in rows as tall as the tallest light-map in them. The picture starts
   at 256 pixels a side and doubles until everything fits, up to
   LIGHT_SIDE_LIMIT. A shipped map's lighting lump fills a picture of
   1,024 or 2,048 pixels a side. */

/* Places every lit face's light-map in a picture of `side` pixels a
   side. Returns 1 when they all fit. */
static int place_light_maps(
    const World *world, LightPlacement *placements, long side) {

    long x = 0;
    long y = 0;
    long shelf = 0;
    long face;

    for (face = 0; face < world->file->face_count; face++) {
        long width;
        long height;
        if (world->faces[face].kind != WORLD_FACE_LIT) {
            continue;
        }
        width = placements[face].width + 2;
        height = placements[face].height + 2;
        if (width > side) {
            return 0;
        }
        if (x + width > side) {
            x = 0;
            y += shelf;
            shelf = 0;
        }
        if (y + height > side) {
            return 0;
        }
        placements[face].x = x;
        placements[face].y = y;
        x += width;
        if (height > shelf) {
            shelf = height;
        }
    }
    return 1;
}

/* Makes a light-map sample brighter in the way the game's default
   gamma does, roughly, so that dark corners stay readable. */
static unsigned char brighten(unsigned char sample) {

    double value = pow((double)sample / 255.0, 0.6) * 255.0;

    return (unsigned char)(value > 255.0 ? 255.0 : value);
}

/* Copies face `face`'s light-map, with its border, into the picture. */
static void copy_light_map(
    World *world, const LightPlacement *placement, long face) {

    const unsigned char *samples =
        world->file->lighting + world->file->faces[face].light_place;
    long row;
    long column;

    for (row = -1; row <= placement->height; row++) {
        long from_row = row < 0
            ? 0
            : row >= placement->height ? placement->height - 1 : row;
        for (column = -1; column <= placement->width; column++) {
            long from_column = column < 0
                ? 0
                : column >= placement->width ? placement->width - 1 : column;
            const unsigned char *from =
                samples + (from_row * placement->width + from_column) * 3;
            unsigned char *to = world->light_pixels +
                                ((placement->y + 1 + row) * world->light_side +
                                 placement->x + 1 + column) *
                                    3;
            to[0] = brighten(from[0]);
            to[1] = brighten(from[1]);
            to[2] = brighten(from[2]);
        }
    }
}

/* Measures each face's light-map and decides which faces are lit. */
static void measure_light_maps(World *world, LightPlacement *placements) {

    const HalfLifeBspFile *file = world->file;
    long face;

    for (face = 0; face < file->face_count; face++) {
        const HalfLifeBspFace *record = &file->faces[face];
        const HalfLifeBspTexinfo *texinfo = &file->texinfos[record->texinfo];
        long width;
        long height;
        long i;
        int axis;
        if (world->faces[face].kind != WORLD_FACE_LIT) {
            continue;
        }
        if (record->light_place < 0 || record->styles[0] == 255 ||
            (texinfo->flags & 1) != 0 ||
            !half_life_bsp_light_map_size(file, face, &width, &height) ||
            (double)record->light_place + (double)width * (double)height * 3.0 >
                (double)file->lighting_length) {
            world->faces[face].kind = WORLD_FACE_UNLIT;
            continue;
        }
        placements[face].width = width;
        placements[face].height = height;
        placements[face].lowest[0] = 1e30f;
        placements[face].lowest[1] = 1e30f;
        for (i = 0; i < world->faces[face].point_count; i++) {
            float units[2];
            texture_units(file, face, i, units);
            for (axis = 0; axis < 2; axis++) {
                if (units[axis] < placements[face].lowest[axis]) {
                    placements[face].lowest[axis] = units[axis];
                }
            }
        }
        for (axis = 0; axis < 2; axis++) {
            placements[face].lowest[axis] = (float)floor(
                placements[face].lowest[axis] / LIGHT_SAMPLE_UNITS);
        }
    }
}

/* Packs the light-maps and sets each lit face's points' light
   coordinates. Faces that do not fit are drawn unlit. */
static void build_light_maps(World *world) {

    const HalfLifeBspFile *file = world->file;
    LightPlacement *placements =
        allocate((size_t)file->face_count, sizeof *placements);
    long side;
    long face;

    measure_light_maps(world, placements);
    for (side = 256; side <= LIGHT_SIDE_LIMIT; side *= 2) {
        if (place_light_maps(world, placements, side)) {
            break;
        }
    }
    if (side > LIGHT_SIDE_LIMIT || file->lighting_length == 0) {
        for (face = 0; face < file->face_count; face++) {
            if (world->faces[face].kind == WORLD_FACE_LIT) {
                world->faces[face].kind = WORLD_FACE_UNLIT;
            }
        }
        free(placements);
        return;
    }
    world->light_side = side;
    world->light_pixels = allocate((size_t)(side * side * 3), 1);
    for (face = 0; face < file->face_count; face++) {
        const LightPlacement *placement = &placements[face];
        long i;
        if (world->faces[face].kind != WORLD_FACE_LIT) {
            continue;
        }
        copy_light_map(world, placement, face);
        for (i = 0; i < world->faces[face].point_count; i++) {
            WorldPoint *point =
                &world->points[world->faces[face].first_point + i];
            float units[2];
            texture_units(file, face, i, units);
            point->light[0] = ((float)placement->x + 1.5f +
                               units[0] / LIGHT_SAMPLE_UNITS -
                               placement->lowest[0]) /
                              (float)side;
            point->light[1] = ((float)placement->y + 1.5f +
                               units[1] / LIGHT_SAMPLE_UNITS -
                               placement->lowest[1]) /
                              (float)side;
        }
    }
    free(placements);
}

/* Turns every face into points, and picks how each is coloured. */
static void build_faces(World *world) {

    const HalfLifeBspFile *file = world->file;
    long face;
    long model;
    long next = 0;
    size_t total = 0;

    /* Faces may share runs of surfedges, so the points are counted face
       by face rather than taken from the number of surfedges. */
    for (face = 0; face < file->face_count; face++) {
        if (file->faces[face].edge_count > 0) {
            total += (size_t)file->faces[face].edge_count;
        }
    }
    world->faces = allocate((size_t)file->face_count, sizeof *world->faces);
    world->points = allocate(total, sizeof *world->points);
    for (face = 0; face < file->face_count; face++) {
        const HalfLifeBspFace *record = &file->faces[face];
        const HalfLifeBspPlane *plane = &file->planes[record->plane];
        WorldFace *built = &world->faces[face];
        float up = record->side ? -plane->normal.z : plane->normal.z;
        float across = (float)fabs(plane->normal.x) * 0.1f;
        long i;
        built->first_point = next;
        built->point_count = record->edge_count > 0 ? record->edge_count : 0;
        built->texture = -1;
        built->shade = 0.55f + 0.3f * up + across;
        built->kind = is_sky(file, record->texinfo)
            ? WORLD_FACE_SKY
            : WORLD_FACE_LIT;
        built->tool = is_tool(file, record->texinfo);
        built->opacity = 1.0f;
        for (i = 0; i < record->edge_count; i++) {
            const HalfLifeBspVector *vertex =
                &file->vertices[corner(file, record->first_edge + i)];
            WorldPoint *point = &world->points[next++];
            point->position[0] = vertex->x;
            point->position[1] = vertex->y;
            point->position[2] = vertex->z;
        }
    }
    world->point_count = next;
    for (model = 0; model < file->model_count; model++) {
        const HalfLifeBspModel *record = &file->models[model];
        for (face = record->first_face;
             face < record->first_face + record->face_count &&
             face < file->face_count;
             face++) {
            long i;
            if (face < 0) {
                continue;
            }
            world->faces[face].model = model;
            world->faces[face].opacity = world->model_opacity[model];
            world->faces[face].additive = world->model_additive[model];
            for (i = 0; i < world->faces[face].point_count; i++) {
                float *position =
                    world->points[world->faces[face].first_point + i].position;
                position[0] += world->model_offsets[model * 3 + 0];
                position[1] += world->model_offsets[model * 3 + 1];
                position[2] += world->model_offsets[model * 3 + 2];
            }
        }
    }
}

/* Brush entities and leaves

   The game draws a brush entity when its box touches a leaf that can be
   seen. Brush entities do not move here, so each one's leaves are found
   once, by pushing its box down the world's drawing tree. The walk
   keeps its own stack rather than recursing, since the file sets the
   depth. */

/* Collects the leaves the box from `low` to `high` touches into
   `leaves`, which holds `room` entries. Returns how many there are,
   which may be more than `room`; only the first `room` are written. */
static long leaves_in_box(
    const World *world,
    const float low[3],
    const float high[3],
    long *leaves,
    long room) {

    const HalfLifeBspFile *file = world->file;
    long stack_room = 2 * file->node_count + 2;
    long *stack = allocate((size_t)stack_room, sizeof *stack);
    long depth = 0;
    long found = 0;
    /* A tree visits each node once, so more steps than that mean the
       file's children form a loop; the walk then stops. */
    long steps_left = stack_room;

    stack[depth++] = file->models[0].headnodes[0];
    while (depth > 0 && steps_left-- > 0) {
        long node = stack[--depth];
        const HalfLifeBspNode *record;
        const HalfLifeBspPlane *plane;
        float near_distance;
        float far_distance;
        int axis;
        if (node < 0) {
            long leaf = -(node + 1);
            if (leaf > 0) {
                if (found < room) {
                    leaves[found] = leaf;
                }
                found++;
            }
            continue;
        }
        if (node >= file->node_count) {
            continue;
        }
        record = &file->nodes[node];
        plane = &file->planes[record->plane];
        near_distance = -plane->distance;
        far_distance = -plane->distance;
        for (axis = 0; axis < 3; axis++) {
            float n = axis == 0
                ? plane->normal.x
                : axis == 1 ? plane->normal.y : plane->normal.z;
            near_distance += n * (n >= 0 ? low[axis] : high[axis]);
            far_distance += n * (n >= 0 ? high[axis] : low[axis]);
        }
        if (far_distance >= 0 && depth < stack_room) {
            stack[depth++] = record->children[0];
        }
        if (near_distance < 0 && depth < stack_room) {
            stack[depth++] = record->children[1];
        }
    }
    free(stack);
    return found;
}

/* Gives the box of model `model`, moved by its offset. */
static void model_box(
    const World *world, long model, float low[3], float high[3]) {

    const HalfLifeBspModel *record = &world->file->models[model];
    const float *offset = world->model_offsets + model * 3;

    low[0] = record->mins.x + offset[0];
    low[1] = record->mins.y + offset[1];
    low[2] = record->mins.z + offset[2];
    high[0] = record->maxs.x + offset[0];
    high[1] = record->maxs.y + offset[1];
    high[2] = record->maxs.z + offset[2];
}

/* Finds the leaves of every brush entity's model. */
static void build_model_leaves(World *world) {

    const HalfLifeBspFile *file = world->file;
    long total = 0;
    long model;
    long *scratch = allocate((size_t)file->leaf_count, sizeof *scratch);

    world->model_leaf_first =
        allocate((size_t)file->model_count, sizeof *world->model_leaf_first);
    world->model_leaf_count =
        allocate((size_t)file->model_count, sizeof *world->model_leaf_count);
    for (model = 1; model < file->model_count; model++) {
        float low[3];
        float high[3];
        long count;
        model_box(world, model, low, high);
        count = leaves_in_box(world, low, high, scratch, file->leaf_count);
        world->model_leaf_count[model] =
            count < file->leaf_count ? count : file->leaf_count;
        total += world->model_leaf_count[model];
    }
    world->model_leaves = allocate((size_t)total, sizeof *world->model_leaves);
    total = 0;
    for (model = 1; model < file->model_count; model++) {
        float low[3];
        float high[3];
        model_box(world, model, low, high);
        world->model_leaf_first[model] = total;
        leaves_in_box(
            world,
            low,
            high,
            world->model_leaves + total,
            world->model_leaf_count[model]);
        total += world->model_leaf_count[model];
    }
    free(scratch);
}

/* Reads the next token of entity text from `*at`: a quoted string, a
   brace, or nothing at the end. Copies it into `token`, of `room`
   bytes, and returns 1, or returns 0 at the end of the text. */
static int next_token(const char **at, char *token, size_t room) {

    const char *p = *at;
    size_t length = 0;

    while (*p != '\0' && isspace((unsigned char)*p)) {
        p++;
    }
    if (*p == '\0') {
        return 0;
    }
    if (*p == '{' || *p == '}') {
        token[0] = *p;
        token[1] = '\0';
        *at = p + 1;
        return 1;
    }
    if (*p == '"') {
        p++;
        while (*p != '\0' && *p != '"') {
            if (length + 1 < room) {
                token[length++] = *p;
            }
            p++;
        }
        if (*p == '"') {
            p++;
        }
    } else {
        while (*p != '\0' && !isspace((unsigned char)*p)) {
            if (length + 1 < room) {
                token[length++] = *p;
            }
            p++;
        }
    }
    token[length] = '\0';
    *at = p;
    return 1;
}

/* The game's render modes, the values of an entity's `rendermode`. */
enum {
    RENDER_NORMAL = 0,
    RENDER_COLOUR = 1,
    RENDER_TEXTURE = 2,
    RENDER_GLOW = 3,
    RENDER_SOLID = 4,
    RENDER_ADDITIVE = 5
};

/* Sets how model `number` is drawn from its entity's `rendermode` and
   `renderamt` values, each empty when the key is left out. The game
   reads a missing or unreadable value as 0, so a brush entity with a
   see-through mode and no amount is not drawn at all; the normal and
   solid modes draw it whole whatever the amount. */
static void set_model_rendering(
    World *world, long number, const char *mode_text, const char *amount_text) {

    int mode = atoi(mode_text);
    long amount = atol(amount_text);

    if (amount < 0) {
        amount = 0;
    }
    if (amount > 255) {
        amount = 255;
    }
    if (mode == RENDER_NORMAL || mode == RENDER_SOLID || mode < 0 ||
        mode > RENDER_ADDITIVE) {
        world->model_opacity[number] = 1.0f;
        world->model_additive[number] = 0;
    } else {
        world->model_opacity[number] = (float)amount / 255.0f;
        world->model_additive[number] =
            (unsigned char)(mode == RENDER_ADDITIVE || mode == RENDER_GLOW);
    }
}

/* Gives `items`, an array of `count` items of `size` bytes, with room
   for one more: the same array, or a larger one that replaces it. The
   room doubles each time it is full, so it is the smallest power of
   two that holds `count`. Stops the program when memory runs out. */
static void *make_room(void *items, long count, size_t size) {

    void *grown;

    if (count != 0 && (count & (count - 1)) != 0) {
        return items;
    }
    grown = realloc(items, (size_t)(count == 0 ? 1 : count * 2) * size);
    if (grown == NULL) {
        fprintf(stderr, "visibility_viewer: out of memory\n");
        exit(EXIT_FAILURE);
    }
    return grown;
}

/* Adds a marker at (`x`, `y`, `z`), and finds the leaf that holds it. */
static void add_marker(World *world, float x, float y, float z) {

    long count = world->marker_count;
    float *at;

    world->markers =
        make_room(world->markers, count, 3 * sizeof *world->markers);
    world->marker_leaves =
        make_room(world->marker_leaves, count, sizeof *world->marker_leaves);
    at = world->markers + count * 3;
    at[0] = x;
    at[1] = y;
    at[2] = z;
    world->marker_leaves[count] = world_find_leaf(world, at);
    world->marker_count = count + 1;
}

/* Reads what the viewer needs from the entities: where to start, the
   first spawn point of the most preferred class or else the middle of
   the world, how far each brush entity's model is moved by its
   `origin`, and how it is drawn. Copies the first entity's `wad` key
   into `wads`, which has VALUE_ROOM bytes, or leaves it empty. */
static void read_entities(World *world, char *wads) {

    static const char *const classes[] = {
        "info_player_start",
        "info_player_deathmatch",
        "info_player_counterterrorist",
        "info_player_terrorist"
    };
    const HalfLifeBspFile *file = world->file;
    int best = 4;
    int entity = -1;
    const char *at = file->entities;
    char key[256];
    char value[VALUE_ROOM];
    char classname[256] = "";
    char origin[256] = "";
    char model[256] = "";
    char render_mode[256] = "";
    char render_amount[256] = "";
    long number;

    wads[0] = '\0';
    world->model_offsets =
        allocate((size_t)file->model_count * 3, sizeof *world->model_offsets);
    world->model_opacity =
        allocate((size_t)file->model_count, sizeof *world->model_opacity);
    world->model_additive =
        allocate((size_t)file->model_count, sizeof *world->model_additive);
    for (number = 0; number < file->model_count; number++) {
        world->model_opacity[number] = 1.0f;
    }
    if (file->model_count > 0) {
        world->start[0] = (file->models[0].mins.x + file->models[0].maxs.x) / 2;
        world->start[1] = (file->models[0].mins.y + file->models[0].maxs.y) / 2;
        world->start[2] = (file->models[0].mins.z + file->models[0].maxs.z) / 2;
    }
    while (at != NULL && next_token(&at, key, sizeof key)) {
        if (key[0] == '{') {
            classname[0] = '\0';
            origin[0] = '\0';
            model[0] = '\0';
            render_mode[0] = '\0';
            render_amount[0] = '\0';
            entity++;
            continue;
        }
        if (key[0] == '}') {
            int i;
            float x;
            float y;
            float z;
            int brush_entity = model[0] == '*' &&
                               sscanf(model + 1, "%ld", &number) == 1 &&
                               number > 0 && number < file->model_count;
            if (brush_entity && sscanf(origin, "%f %f %f", &x, &y, &z) == 3) {
                world->model_offsets[number * 3 + 0] = x;
                world->model_offsets[number * 3 + 1] = y;
                world->model_offsets[number * 3 + 2] = z;
            }
            if (brush_entity) {
                set_model_rendering(world, number, render_mode, render_amount);
            } else if (model[0] != '\0' &&
                       sscanf(origin, "%f %f %f", &x, &y, &z) == 3) {
                add_marker(world, x, y, z);
            }
            for (i = 0; i < best; i++) {
                if (strcmp(classname, classes[i]) == 0 &&
                    sscanf(origin, "%f %f %f", &x, &y, &z) == 3) {
                    best = i;
                    world->start[0] = x;
                    world->start[1] = y;
                    world->start[2] = z + EYE_HEIGHT;
                    break;
                }
            }
            continue;
        }
        if (!next_token(&at, value, sizeof value)) {
            break;
        }
        if (entity == 0 && strcmp(key, "wad") == 0) {
            strcpy(wads, value);
        }
        /* A value too long for these is cut short; no class, origin
           or model number the viewer uses comes near 255 bytes. */
        value[sizeof classname - 1] = '\0';
        if (strcmp(key, "classname") == 0) {
            strcpy(classname, value);
        } else if (strcmp(key, "origin") == 0) {
            strcpy(origin, value);
        } else if (strcmp(key, "model") == 0) {
            strcpy(model, value);
        } else if (strcmp(key, "rendermode") == 0) {
            strcpy(render_mode, value);
        } else if (strcmp(key, "renderamt") == 0) {
            strcpy(render_amount, value);
        }
    }
}

/* Textures

   Each texture's picture is turned into red, green, blue and alpha and
   stretched, nearest pixel first, to sides that are powers of two, so
   that it keeps its hard pixel edges up close as in the game. The WAD
   files are read whole, searched, and freed once every texture has its
   picture; their pixels are copied, so the world keeps no pointer into
   them. */

/* Gives the part of `path` after its last slash or backslash. */
static const char *base_name(const char *path) {

    const char *name = path;
    const char *at;

    for (at = path; *at != '\0'; at++) {
        if (*at == '/' || *at == '\\') {
            name = at + 1;
        }
    }
    return name;
}

/* Says whether a picture of `width` by `height` pixels can be drawn. */
static int sides_fit(unsigned long width, unsigned long height) {
    return width > 0 && height > 0 && width <= TEXTURE_SIDE_LIMIT &&
           height <= TEXTURE_SIDE_LIMIT;
}

/* Gives the smallest power of two that is at least `side`. */
static long power_of_two(long side) {

    long power = 1;

    while (power < side) {
        power *= 2;
    }
    return power;
}

/* Builds `texture`, for the texture named `name`, from a picture of
   `width` by `height` colour numbers and the 256 `colours` it is drawn
   with, three bytes each. The sides must fit `sides_fit`. */
static void make_texture(
    WorldTexture *texture,
    const char *name,
    const unsigned char *picture,
    unsigned long width,
    unsigned long height,
    const unsigned char *colours) {

    int see_through = name[0] == '{';
    long x;
    long y;

    texture->width = power_of_two((long)width);
    texture->height = power_of_two((long)height);
    texture->pixels =
        allocate((size_t)(texture->width * texture->height * 4), 1);
    for (y = 0; y < texture->height; y++) {
        long from_row = y * (long)height / texture->height;
        const unsigned char *row = picture + from_row * (long)width;
        for (x = 0; x < texture->width; x++) {
            unsigned int number = row[x * (long)width / texture->width];
            unsigned char *to =
                texture->pixels + (y * texture->width + x) * 4;
            if (see_through && number == 255) {
                to[0] = 0;
                to[1] = 0;
                to[2] = 0;
                to[3] = 0;
            } else {
                to[0] = colours[number * 3 + 0];
                to[1] = colours[number * 3 + 1];
                to[2] = colours[number * 3 + 2];
                to[3] = 255;
            }
        }
    }
}

/* Joins `folder` and `name` into `path`, which has PATH_ROOM bytes.
   Returns 1, or 0 with `path` empty when they do not fit. */
static int join_path(char *path, const char *folder, const char *name) {

    size_t folder_length = strlen(folder);
    size_t name_length = strlen(name);

    if (folder_length + name_length + 2 > PATH_ROOM) {
        path[0] = '\0';
        return 0;
    }
    memmove(path, folder, folder_length);
    path[folder_length] = '/';
    memmove(path + folder_length + 1, name, name_length + 1);
    return 1;
}

/* Reads the WAD file at `path`. Returns it, to be freed with
   `wad3_free`, or NULL when it cannot be read or is refused. */
static Wad3File *read_wad(const char *path) {

    unsigned long length = 0;
    unsigned char *bytes = read_whole_file(path, &length);
    Wad3File *wad;

    if (bytes == NULL) {
        return NULL;
    }
    wad = wad3_read(bytes, length, NULL);
    free(bytes);
    return wad;
}

/* Finds and reads the WAD file that the `wad` key names as `named`: at
   that path, then by its file name in `map_folder`, in the folder above
   that, and in each of the `folder_count` `folders`. Returns it, to be
   freed with `wad3_free`, or NULL when it is found nowhere. */
static Wad3File *find_wad(
    const char *named,
    const char *map_folder,
    char *const *folders,
    int folder_count) {

    const char *name = base_name(named);
    char above[PATH_ROOM];
    char path[PATH_ROOM];
    Wad3File *wad = read_wad(named);
    int i;

    if (wad == NULL && join_path(path, map_folder, name)) {
        wad = read_wad(path);
    }
    if (wad == NULL && join_path(above, map_folder, "..") &&
        join_path(path, above, name)) {
        wad = read_wad(path);
    }
    for (i = 0; wad == NULL && i < folder_count; i++) {
        if (join_path(path, folders[i], name)) {
            wad = read_wad(path);
        }
    }
    return wad;
}

/* Finds the texture named `name` in the first of the `count` WAD files
   of `wads` that holds one. Returns it, or NULL. */
static const Wad3Texture *find_texture(
    Wad3File *const *wads, int count, const char *name) {

    int w;

    for (w = 0; w < count; w++) {
        unsigned long e;
        for (e = 0; e < wads[w]->header.entry_count; e++) {
            const Wad3Entry *entry = &wads[w]->entries[e];
            if (entry->directory_entry.type == WAD3_TYPE_TEXTURE &&
                entry->texture != NULL && entry->texture->pixels_1 != NULL &&
                sides_fit(entry->texture->width, entry->texture->height) &&
                same_texture_name(entry->directory_entry.name, name)) {
                return entry->texture;
            }
        }
    }
    return NULL;
}

/* Reads every WAD file that `wads`, the world's `wad` key, names, into
   `opened`, which has room for WAD_LIMIT, and counts them in the world.
   Returns how many were read. */
static int open_wads(
    World *world,
    const char *map_path,
    const char *wads,
    char *const *folders,
    int folder_count,
    Wad3File **opened) {

    char map_folder[PATH_ROOM];
    char named[PATH_ROOM];
    size_t folder_length = (size_t)(base_name(map_path) - map_path);
    const char *at = wads;
    int count = 0;

    if (folder_length == 0 || folder_length > PATH_ROOM) {
        strcpy(map_folder, ".");
    } else {
        memcpy(map_folder, map_path, folder_length - 1);
        map_folder[folder_length - 1] = '\0';
    }
    /* Names are parted by semicolons; spaces around a name are not
       part of it. */
    while (*at != '\0') {
        size_t length = strcspn(at, ";");
        const char *end = at + length;
        while (at < end && *at == ' ') {
            at++;
        }
        while (end > at && end[-1] == ' ') {
            end--;
        }
        if (end > at && (size_t)(end - at) < PATH_ROOM) {
            memcpy(named, at, (size_t)(end - at));
            named[end - at] = '\0';
            world->wads_named++;
            if (count < WAD_LIMIT) {
                opened[count] =
                    find_wad(named, map_folder, folders, folder_count);
                if (opened[count] != NULL) {
                    count++;
                }
            }
        }
        at += strcspn(at, ";");
        if (*at == ';') {
            at++;
        }
    }
    world->wads_found = count;
    return count;
}

/* Gives each face with a texture picture its texture and its points'
   texture coordinates. A face's coordinates count in the texture's
   sides as the map records them, as the game's do, or in the picture's
   when the map records none. */
static void place_textures(World *world) {

    const HalfLifeBspFile *file = world->file;
    long face;

    for (face = 0; face < file->face_count; face++) {
        WorldFace *built = &world->faces[face];
        long number = file->texinfos[file->faces[face].texinfo].texture;
        float width;
        float height;
        long i;
        if (built->kind == WORLD_FACE_SKY || number < 0 ||
            number >= file->texture_count ||
            world->textures[number].pixels == NULL) {
            continue;
        }
        built->texture = number;
        width = (float)file->textures[number].width;
        height = (float)file->textures[number].height;
        if (width <= 0.0f || height <= 0.0f) {
            width = (float)world->textures[number].width;
            height = (float)world->textures[number].height;
        }
        for (i = 0; i < built->point_count; i++) {
            WorldPoint *point = &world->points[built->first_point + i];
            float units[2];
            texture_units(file, face, i, units);
            point->texture[0] = units[0] / width;
            point->texture[1] = units[1] / height;
        }
    }
}

/* Puts every face number in `face_order`, faces of the same texture
   together and faces with none first, by counting. */
static void order_faces(World *world) {

    const HalfLifeBspFile *file = world->file;
    long *starts =
        allocate((size_t)file->texture_count + 2, sizeof *starts);
    long face;
    long key;

    world->face_order =
        allocate((size_t)file->face_count, sizeof *world->face_order);
    for (face = 0; face < file->face_count; face++) {
        starts[world->faces[face].texture + 2]++;
    }
    for (key = 1; key < file->texture_count + 2; key++) {
        starts[key] += starts[key - 1];
    }
    for (face = 0; face < file->face_count; face++) {
        world->face_order[starts[world->faces[face].texture + 1]++] = face;
    }
    free(starts);
}

/* Finds a picture for every texture, in the map or in the WAD files
   that `wads`, the world's `wad` key, names, then places the textures
   on the faces and orders the faces by texture. */
static void build_textures(
    World *world,
    const char *map_path,
    const char *wads,
    char *const *folders,
    int folder_count) {

    const HalfLifeBspFile *file = world->file;
    Wad3File *opened[WAD_LIMIT];
    int opened_count =
        open_wads(world, map_path, wads, folders, folder_count, opened);
    long texture;
    int i;

    world->textures =
        allocate((size_t)file->texture_count, sizeof *world->textures);
    /* C89 does not promise that a pointer of all zero bits, as calloc
       leaves it, is NULL, and world_free frees every picture. */
    for (texture = 0; texture < file->texture_count; texture++) {
        world->textures[texture].pixels = NULL;
    }
    for (texture = 0; texture < file->texture_count; texture++) {
        const HalfLifeBspTexture *record = &file->textures[texture];
        const Wad3Texture *found;
        if (!record->has_record) {
            continue;
        }
        world->texture_count++;
        found = find_texture(opened, opened_count, record->name);
        if (record->stored && record->pictures[0] != NULL &&
            sides_fit(record->width, record->height)) {
            make_texture(
                &world->textures[texture],
                record->name,
                record->pictures[0],
                record->width,
                record->height,
                record->colours);
        } else if (found != NULL) {
            make_texture(
                &world->textures[texture],
                record->name,
                found->pixels_1,
                found->width,
                found->height,
                found->colours.colours);
        }
        if (world->textures[texture].pixels != NULL) {
            world->textures_found++;
        }
    }
    for (i = 0; i < opened_count; i++) {
        wad3_free(opened[i]);
    }
    place_textures(world);
    order_faces(world);
}

/* Quake maps

   A Quake map, version 29, is read with `quake_bsp_reader.h` and copied
   into a `HalfLifeBspFile` that the viewer owns, so that the rest of
   the viewer reads one kind of map. The records are the same in both.
   A Quake light-map has one byte a sample, its brightness, which the
   copy repeats as red, green and blue. A Quake texture holds no
   colours; its pixels are positions in the game's palette, the 768
   bytes of `gfx/palette.lmp`, which the copy gives every texture. */

/* The size of a palette: 256 colours of red, green and blue. */
#define PALETTE_SIZE 768

/* Gives the little-endian 32-bit number at `at`. */
static unsigned long pak_number(const unsigned char *at) {
    return (unsigned long)at[0] | (unsigned long)at[1] << 8 |
           (unsigned long)at[2] << 16 | (unsigned long)at[3] << 24;
}

/* Looks for `gfx/palette.lmp` in the PAK file at `path`. A PAK file
   starts with `PACK` and the place and length of its directory, whose
   entries are 64 bytes: a name of 56 bytes, then the place and length
   of the file. Returns 1 with the palette in `palette`, or 0. */
static int palette_from_pak(const char *path, unsigned char *palette) {

    unsigned long length = 0;
    unsigned char *bytes = read_whole_file(path, &length);
    unsigned long directory;
    unsigned long directory_length;
    unsigned long entry;
    int found = 0;

    if (bytes == NULL) {
        return 0;
    }
    if (length >= 12 && memcmp(bytes, "PACK", 4) == 0) {
        directory = pak_number(bytes + 4);
        directory_length = pak_number(bytes + 8);
        if (directory <= length && directory_length <= length - directory) {
            for (entry = 0; entry + 64 <= directory_length && !found;
                 entry += 64) {
                const unsigned char *record = bytes + directory + entry;
                unsigned long place = pak_number(record + 56);
                if (memcmp(record, "gfx/palette.lmp", 16) == 0 &&
                    pak_number(record + 60) == PALETTE_SIZE &&
                    place <= length && length - place >= PALETTE_SIZE) {
                    memcpy(palette, bytes + place, PALETTE_SIZE);
                    found = 1;
                }
            }
        }
    }
    free(bytes);
    return found;
}

/* Looks for the palette in `folder`: loose, as `gfx/palette.lmp`, or
   in `pak0.pak` to `pak9.pak`. Returns 1 with it in `palette`, or 0. */
static int palette_in_folder(const char *folder, unsigned char *palette) {

    char path[PATH_ROOM];
    char name[16];
    unsigned long length = 0;
    unsigned char *bytes;
    int i;

    if (join_path(path, folder, "gfx/palette.lmp") &&
        (bytes = read_whole_file(path, &length)) != NULL) {
        if (length == PALETTE_SIZE) {
            memcpy(palette, bytes, PALETTE_SIZE);
        }
        free(bytes);
        if (length == PALETTE_SIZE) {
            return 1;
        }
    }
    for (i = 0; i < 10; i++) {
        sprintf(name, "pak%d.pak", i);
        if (join_path(path, folder, name) && palette_from_pak(path, palette)) {
            return 1;
        }
    }
    return 0;
}

/* Looks for the palette in `folder` and in its `id1` folder, where
   Quake keeps its own files. */
static int palette_in_game(const char *folder, unsigned char *palette) {

    char game[PATH_ROOM];

    return palette_in_folder(folder, palette) ||
           (join_path(game, folder, "id1") && palette_in_folder(game, palette));
}

/* Finds Quake's palette for the map at `map_path`: in the map's folder
   and the six folders above it, then in each of the `folder_count`
   `folders`, looking in each as `palette_in_game` does. Returns 1 with
   it in `palette`, or 0. */
static int find_palette(
    const char *map_path,
    char *const *folders,
    int folder_count,
    unsigned char *palette) {

    char folder[PATH_ROOM];
    char above[PATH_ROOM];
    size_t folder_length = (size_t)(base_name(map_path) - map_path);
    int level;
    int i;

    if (folder_length == 0 || folder_length > PATH_ROOM) {
        strcpy(folder, ".");
    } else {
        memcpy(folder, map_path, folder_length - 1);
        folder[folder_length - 1] = '\0';
    }
    for (level = 0; level < 7; level++) {
        if (palette_in_game(folder, palette)) {
            return 1;
        }
        if (!join_path(above, folder, "..")) {
            break;
        }
        strcpy(folder, above);
    }
    for (i = 0; i < folder_count; i++) {
        if (palette_in_game(folders[i], palette)) {
            return 1;
        }
    }
    return 0;
}

/* Gives a copy of `count` items of `size` bytes from `items`, from
   `allocate`. */
static void *copy_items(const void *items, long count, size_t size) {

    void *copy = allocate((size_t)count, size);

    if (count > 0) {
        memcpy(copy, items, (size_t)count * size);
    }
    return copy;
}

static HalfLifeBspVector copy_vector(QuakeBspVector vector) {

    HalfLifeBspVector copy;

    copy.x = vector.x;
    copy.y = vector.y;
    copy.z = vector.z;
    return copy;
}

/* Copies the textures of `quake` into `file`, each given the 256
   colours of `palette`, or, when `palette` is NULL, no picture. */
static void copy_quake_textures(
    HalfLifeBspFile *file,
    const QuakeBspFile *quake,
    const unsigned char *palette) {

    long i;
    int k;

    file->texture_count = quake->texture_count;
    file->texture_places =
        copy_items(quake->texture_places, quake->texture_count, sizeof(long));
    file->textures =
        allocate((size_t)quake->texture_count, sizeof *file->textures);
    for (i = 0; i < quake->texture_count; i++) {
        const QuakeBspTexture *from = &quake->textures[i];
        HalfLifeBspTexture *to = &file->textures[i];
        to->has_record = from->has_record;
        memcpy(to->name, from->name, 16);
        to->width = from->width;
        to->height = from->height;
        for (k = 0; k < 4; k++) {
            unsigned long size =
                (from->width >> k) * (from->height >> k);
            to->offsets[k] = from->offsets[k];
            to->pictures[k] = NULL;
            if (from->pictures[k] != NULL) {
                to->pictures[k] = copy_items(from->pictures[k], (long)size, 1);
            }
        }
        to->stored = palette != NULL && from->pictures[0] != NULL;
        to->colour_count = 256;
        if (palette != NULL) {
            memcpy(to->colours, palette, PALETTE_SIZE);
        }
    }
}

/* Gives a copy of the Quake map `quake` as a `HalfLifeBspFile`, to be
   freed with `free_quake_copy`, with each texture given `palette`, as
   `copy_quake_textures` does, and each light-map sample repeated three
   times. */
static HalfLifeBspFile *copy_quake_map(
    const QuakeBspFile *quake, const unsigned char *palette) {

    HalfLifeBspFile *file = allocate(1, sizeof *file);
    long i;
    int k;

    file->header.version = quake->header.version;
    for (k = 0; k < QUAKE_BSP_LUMP_COUNT; k++) {
        file->header.lumps[k].place = quake->header.lumps[k].place;
        file->header.lumps[k].length = quake->header.lumps[k].length;
    }
    file->entity_length = quake->entity_length;
    file->entities = copy_items(quake->entities, quake->entity_length + 1, 1);
    file->plane_count = quake->plane_count;
    file->planes = allocate((size_t)quake->plane_count, sizeof *file->planes);
    for (i = 0; i < quake->plane_count; i++) {
        file->planes[i].normal = copy_vector(quake->planes[i].normal);
        file->planes[i].distance = quake->planes[i].distance;
        file->planes[i].type = quake->planes[i].type;
    }
    copy_quake_textures(file, quake, palette);
    file->vertex_count = quake->vertex_count;
    file->vertices =
        allocate((size_t)quake->vertex_count, sizeof *file->vertices);
    for (i = 0; i < quake->vertex_count; i++) {
        file->vertices[i] = copy_vector(quake->vertices[i]);
    }
    file->visibility_length = quake->visibility_length;
    file->visibility =
        copy_items(quake->visibility, quake->visibility_length, 1);
    file->node_count = quake->node_count;
    file->nodes = allocate((size_t)quake->node_count, sizeof *file->nodes);
    for (i = 0; i < quake->node_count; i++) {
        const QuakeBspNode *from = &quake->nodes[i];
        HalfLifeBspNode *to = &file->nodes[i];
        to->plane = from->plane;
        for (k = 0; k < 3; k++) {
            to->mins[k] = from->mins[k];
            to->maxs[k] = from->maxs[k];
        }
        to->children[0] = from->children[0];
        to->children[1] = from->children[1];
        to->first_face = from->first_face;
        to->face_count = from->face_count;
    }
    file->texinfo_count = quake->texinfo_count;
    file->texinfos =
        allocate((size_t)quake->texinfo_count, sizeof *file->texinfos);
    for (i = 0; i < quake->texinfo_count; i++) {
        for (k = 0; k < 4; k++) {
            file->texinfos[i].s[k] = quake->texinfos[i].s[k];
            file->texinfos[i].t[k] = quake->texinfos[i].t[k];
        }
        file->texinfos[i].texture = quake->texinfos[i].texture;
        file->texinfos[i].flags = quake->texinfos[i].flags;
    }
    file->face_count = quake->face_count;
    file->faces = allocate((size_t)quake->face_count, sizeof *file->faces);
    for (i = 0; i < quake->face_count; i++) {
        const QuakeBspFace *from = &quake->faces[i];
        HalfLifeBspFace *to = &file->faces[i];
        to->plane = from->plane;
        to->side = from->side;
        to->first_edge = from->first_edge;
        to->edge_count = from->edge_count;
        to->texinfo = from->texinfo;
        memcpy(to->styles, from->styles, 4);
        to->light_place =
            from->light_place < 0 ? from->light_place : from->light_place * 3;
    }
    file->lighting_length = quake->lighting_length * 3;
    file->lighting = allocate((size_t)file->lighting_length, 1);
    for (i = 0; i < file->lighting_length; i++) {
        file->lighting[i] = quake->lighting[i / 3];
    }
    file->clipnode_count = quake->clipnode_count;
    file->clipnodes =
        allocate((size_t)quake->clipnode_count, sizeof *file->clipnodes);
    for (i = 0; i < quake->clipnode_count; i++) {
        file->clipnodes[i].plane = quake->clipnodes[i].plane;
        file->clipnodes[i].children[0] = quake->clipnodes[i].children[0];
        file->clipnodes[i].children[1] = quake->clipnodes[i].children[1];
    }
    file->leaf_count = quake->leaf_count;
    file->leaves = allocate((size_t)quake->leaf_count, sizeof *file->leaves);
    for (i = 0; i < quake->leaf_count; i++) {
        const QuakeBspLeaf *from = &quake->leaves[i];
        HalfLifeBspLeaf *to = &file->leaves[i];
        to->contents = from->contents;
        to->visibility_place = from->visibility_place;
        for (k = 0; k < 3; k++) {
            to->mins[k] = from->mins[k];
            to->maxs[k] = from->maxs[k];
        }
        to->first_marksurface = from->first_marksurface;
        to->marksurface_count = from->marksurface_count;
        memcpy(to->ambient, from->ambient, 4);
    }
    file->marksurface_count = quake->marksurface_count;
    file->marksurfaces = copy_items(
        quake->marksurfaces, quake->marksurface_count, sizeof(unsigned int));
    file->edge_count = quake->edge_count;
    file->edges = allocate((size_t)quake->edge_count, sizeof *file->edges);
    for (i = 0; i < quake->edge_count; i++) {
        file->edges[i].vertices[0] = quake->edges[i].vertices[0];
        file->edges[i].vertices[1] = quake->edges[i].vertices[1];
    }
    file->surfedge_count = quake->surfedge_count;
    file->surfedges =
        copy_items(quake->surfedges, quake->surfedge_count, sizeof(long));
    file->model_count = quake->model_count;
    file->models = allocate((size_t)quake->model_count, sizeof *file->models);
    for (i = 0; i < quake->model_count; i++) {
        const QuakeBspModel *from = &quake->models[i];
        HalfLifeBspModel *to = &file->models[i];
        to->mins = copy_vector(from->mins);
        to->maxs = copy_vector(from->maxs);
        to->origin = copy_vector(from->origin);
        for (k = 0; k < 4; k++) {
            to->headnodes[k] = from->headnodes[k];
        }
        to->visible_leaves = from->visible_leaves;
        to->first_face = from->first_face;
        to->face_count = from->face_count;
    }
    return file;
}

/* Frees a copy made by `copy_quake_map`. */
static void free_quake_copy(HalfLifeBspFile *file) {

    long i;
    int k;

    if (file == NULL) {
        return;
    }
    for (i = 0; i < file->texture_count; i++) {
        for (k = 0; k < 4; k++) {
            free(file->textures[i].pictures[k]);
        }
    }
    free(file->entities);
    free(file->planes);
    free(file->texture_places);
    free(file->textures);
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

/* Reads the Quake map of `length` bytes at `bytes`, from `path`, and
   gives the viewer's copy of it, or NULL with a sentence in `message`.
   Sets the world's `quake` and `palette_found`. */
static HalfLifeBspFile *read_quake_map(
    World *world,
    const unsigned char *bytes,
    unsigned long length,
    const char *path,
    char *const *folders,
    int folder_count,
    char *message) {

    QuakeBspProblem problem = { 0 };
    QuakeBspFile *quake = quake_bsp_read(bytes, length, &problem);
    unsigned char palette[PALETTE_SIZE];
    HalfLifeBspFile *file;

    if (quake == NULL) {
        sprintf(
            message,
            "%.900s was refused: %.60s, at offset %lu",
            path,
            problem.fault,
            problem.offset);
        return NULL;
    }
    world->quake = 1;
    world->palette_found =
        find_palette(path, folders, folder_count, palette);
    file = copy_quake_map(quake, world->palette_found ? palette : NULL);
    quake_bsp_free(quake);
    return file;
}

static int world_load(
    World *world,
    const char *path,
    char *const *folders,
    int folder_count,
    char *message) {

    unsigned long length = 0;
    unsigned char *bytes = read_whole_file(path, &length);
    HalfLifeBspProblem problem = { 0 };
    HalfLifeBspFile *file;
    char wads[VALUE_ROOM];

    memset(world, 0, sizeof *world);
    /* Paths in messages are cut to 900 bytes, so that every message
       fits in WORLD_MESSAGE_ROOM. */
    if (bytes == NULL) {
        sprintf(message, "cannot read %.900s", path);
        return 0;
    }
    if (length >= 4 &&
        (bytes[1] != 0 || bytes[2] != 0 || bytes[3] != 0 ||
         (bytes[0] != 29 && bytes[0] != 30))) {
        sprintf(
            message,
            "%.900s is neither a Quake map, version 29, nor a Half-Life "
            "map, version 30",
            path);
        free(bytes);
        return 0;
    }
    if (length >= 4 && bytes[0] == 29) {
        file = read_quake_map(
            world, bytes, length, path, folders, folder_count, message);
        free(bytes);
        if (file == NULL) {
            return 0;
        }
    } else {
        file = half_life_bsp_read(bytes, length, &problem);
        free(bytes);
        if (file == NULL) {
            sprintf(
                message,
                "%.900s was refused: %.60s, at offset %lu",
                path,
                problem.fault,
                problem.offset);
            return 0;
        }
    }
    if (file->model_count == 0 || file->leaf_count == 0 ||
        file->node_count == 0) {
        sprintf(message, "%.900s has no world to draw", path);
        if (world->quake) {
            free_quake_copy(file);
        } else {
            half_life_bsp_free(file);
        }
        memset(world, 0, sizeof *world);
        return 0;
    }
    world->file = file;
    read_entities(world, wads);
    build_faces(world);
    build_light_maps(world);
    build_textures(world, path, wads, folders, folder_count);
    build_model_leaves(world);
    world->row = allocate(
        half_life_bsp_visibility_row_length(file) > 0
            ? (size_t)half_life_bsp_visibility_row_length(file) + 1
            : 1,
        1);
    world->leaf_visible = allocate((size_t)file->leaf_count, 1);
    world->face_visible = allocate((size_t)file->face_count, 1);
    return 1;
}

static void world_free(World *world) {

    long texture;

    if (world->textures != NULL) {
        for (texture = 0; texture < world->file->texture_count; texture++) {
            /* MSVC's code analysis cannot see that build_textures sets
               every picture before anything else can fail, and calls
               this a read of memory never written. */
#if defined(_MSC_VER)
#pragma warning(suppress : 6001)
#endif
            free(world->textures[texture].pixels);
        }
    }
    free(world->textures);
    free(world->face_order);
    if (world->quake) {
        free_quake_copy(world->file);
    } else {
        half_life_bsp_free(world->file);
    }
    free(world->faces);
    free(world->points);
    free(world->light_pixels);
    free(world->model_offsets);
    free(world->model_opacity);
    free(world->model_additive);
    free(world->markers);
    free(world->marker_leaves);
    free(world->model_leaves);
    free(world->model_leaf_first);
    free(world->model_leaf_count);
    free(world->row);
    free(world->leaf_visible);
    free(world->face_visible);
    memset(world, 0, sizeof *world);
}

static long world_find_leaf(const World *world, const float point[3]) {

    const HalfLifeBspFile *file = world->file;
    long node = file->models[0].headnodes[0];
    long steps = 0;

    while (node >= 0 && node < file->node_count && steps <= file->node_count) {
        const HalfLifeBspNode *record = &file->nodes[node];
        const HalfLifeBspPlane *plane = &file->planes[record->plane];
        float distance = plane->normal.x * point[0] +
                         plane->normal.y * point[1] +
                         plane->normal.z * point[2] - plane->distance;
        node = record->children[distance < 0 ? 1 : 0];
        steps++;
    }
    if (node >= 0) {
        return 0;
    }
    return -(node + 1);
}

/* Marks the faces seen in leaf `leaf` as visible. */
static void mark_leaf_faces(World *world, long leaf) {

    const HalfLifeBspFile *file = world->file;
    const HalfLifeBspLeaf *record = &file->leaves[leaf];
    unsigned long i;

    for (i = 0; i < record->marksurface_count; i++) {
        unsigned long mark = record->first_marksurface + i;
        unsigned int face;
        if (mark >= (unsigned long)file->marksurface_count) {
            break;
        }
        face = file->marksurfaces[mark];
        if (face < (unsigned int)file->face_count) {
            world->face_visible[face] = 1;
        }
    }
}

static void world_see_from(World *world, long leaf) {

    const HalfLifeBspFile *file = world->file;
    long visible_leaves = file->models[0].visible_leaves;
    long i;
    long model;

    memset(world->leaf_visible, 0, (size_t)file->leaf_count);
    memset(world->face_visible, 0, (size_t)file->face_count);
    world->everything_visible = !half_life_bsp_visibility_row(
        file, leaf, world->row);
    for (i = 1; i < file->leaf_count && i <= visible_leaves; i++) {
        if (world->everything_visible ||
            (world->row[(i - 1) >> 3] & (1u << ((i - 1) & 7))) != 0) {
            world->leaf_visible[i] = 1;
        }
    }
    if (leaf > 0 && leaf < file->leaf_count) {
        world->leaf_visible[leaf] = 1;
    }
    world->visible_leaf_count = 0;
    for (i = 1; i < file->leaf_count; i++) {
        if (world->leaf_visible[i]) {
            world->visible_leaf_count++;
            mark_leaf_faces(world, i);
        }
    }
    for (model = 1; model < file->model_count; model++) {
        const HalfLifeBspModel *record = &file->models[model];
        int seen = 0;
        for (i = 0; i < world->model_leaf_count[model] && !seen; i++) {
            seen =
                world->leaf_visible
                    [world->model_leaves[world->model_leaf_first[model] + i]];
        }
        for (i = record->first_face;
             seen && i < record->first_face + record->face_count &&
             i < file->face_count;
             i++) {
            if (i >= 0) {
                world->face_visible[i] = 1;
            }
        }
    }
    world->visible_face_count = 0;
    for (i = 0; i < file->face_count; i++) {
        world->visible_face_count += world->face_visible[i];
    }
}

/* The window, the camera and the drawing

   Each frame draws in four passes: the drawn faces, outlined or solid
   and lit; every other face as the viewer is set; the outline of the
   current leaf; and the readout. OpenGL 1.1 in immediate mode is enough
   for a shipped map's few thousand faces, and needs nothing beyond
   what Windows ships with. */

/* Not in Windows' OpenGL 1.1 header. */
#define VIEWER_GL_CLAMP_TO_EDGE 0x812F

/* How the camera sees: horizontal field of view in degrees, as
   Counter-Strike's default, and the near and far planes in map units. */
#define FIELD_OF_VIEW 90.0
#define NEAR_PLANE 4.0
#define FAR_PLANE 32768.0

/* Degrees turned for each unit of raw mouse movement: Half-Life's
   `m_yaw` of 0.022 at a sensitivity of 3. */
#define MOUSE_DEGREES 0.066f

/* Flying speeds: the speed at the start, in map units a second; how
   many times faster Shift makes it; how many times faster each notch of
   the wheel makes it; and how many notches the speed may go either way
   from the start, which allows 54 to 4,657 units a second. */
#define START_SPEED 500.0
#define FAST_FACTOR 3.0f
#define SPEED_RATIO 1.25
#define SPEED_NOTCH_LIMIT 10

/* How often the window title is rewritten, in seconds. */
#define TITLE_INTERVAL 0.25

/* How the faces that cannot be seen are drawn. */
typedef enum HiddenStyle {
    HIDDEN_NOT_DRAWN,
    HIDDEN_WIREFRAME,
    HIDDEN_FADED,
    HIDDEN_STYLE_COUNT
} HiddenStyle;

/* How the faces with tool textures are drawn: solid like any other,
   see-through and unlit over the rest, or not at all. */
typedef enum ToolStyle {
    TOOL_SOLID,
    TOOL_TRANSPARENT,
    TOOL_INVISIBLE,
    TOOL_STYLE_COUNT
} ToolStyle;

/* Which leaves are outlined: every seen leaf's box with the camera's
   leaf, the camera's leaf alone, or none. The locked leaf is outlined
   unless none are. */
typedef enum LeafOutlines {
    OUTLINES_SEEN_LEAVES,
    OUTLINES_CAMERA_LEAF,
    OUTLINES_NONE,
    OUTLINES_STYLE_COUNT
} LeafOutlines;

/* Everything the viewer keeps between frames. */
typedef struct Viewer {
    World world;
    const char *map_name;
    HWND window;
    HDC device;
    HGLRC context;
    double clock_frequency;
    LARGE_INTEGER last_clock;
    double title_timer;
    float position[3];
    /* Degrees: yaw turns left from +x, pitch looks down. */
    float yaw;
    float pitch;
    /* The flying speed, in map units a second, always worked out
       afresh as START_SPEED times SPEED_RATIO to the power
       `speed_notches`, so that notches up and down cancel exactly.
       `wheel_rest` is wheel movement not yet a whole notch, in Windows'
       units of 120 a notch. */
    float speed;
    int speed_notches;
    int wheel_rest;
    float locked_position[3];
    int width;
    int height;
    long camera_leaf;
    long locked_leaf;
    long seen_leaf;
    GLuint light_texture;
    /* The OpenGL name of each texture of the world, by the file's
       numbering, or 0 for a texture with no picture. */
    GLuint *texture_names;
    GLuint font_lists;
    HiddenStyle hidden;
    ToolStyle tools;
    int captured;
    int locked;
    int x_ray;
    LeafOutlines outlines;
    /* 1 to draw the seen faces solid, 0 to outline them. */
    int seen_lit;
    /* 1 to draw solid faces with their textures. */
    int textured;
    /* 1 to show the panel of controls. */
    int panel_shown;
    /* 1 to darken faces with their light-maps, 0 to draw every face at
       full brightness. */
    int lighting;
    /* The width of one character of the readout's font, in pixels. */
    int character_width;
    /* How many pixels the screen has for each pixel at 96 dots an inch,
       which text sizes are given in: 1.5 at Windows' 150% scale. */
    float text_scale;
    int visibility_on;
    int lit_available;
    int running;
} Viewer;

/* Text sizes in pixels at 96 dots an inch: the font's height, a line's
   height, the margin around text, and how far a line's base sits above
   the bottom of its line. */
#define FONT_HEIGHT 15
#define LINE_HEIGHT 18
#define TEXT_MARGIN 8
#define TEXT_DROP 4

/* Gives `pixels` at 96 dots an inch in the screen's pixels. */
static int scaled(const Viewer *viewer, int pixels) {
    return (int)((float)pixels * viewer->text_scale + 0.5f);
}

/* The one viewer, for the window procedure. */
static Viewer viewer_instance;

/* Prints `message` to the console. */
static void complain(const char *message) {
    fprintf(stderr, "visibility_viewer: %s\n", message);
}

/* Captures or frees the mouse. While the left button is held, the
   cursor is hidden and pinned where it was pressed, so that every
   movement turns the camera and the cursor comes back in the same
   place when the button is let go. */
static void set_captured(Viewer *viewer, int captured) {
    if (captured == viewer->captured) {
        return;
    }
    viewer->captured = captured;
    if (captured) {
        POINT cursor;
        RECT pin;
        GetCursorPos(&cursor);
        pin.left = cursor.x;
        pin.top = cursor.y;
        pin.right = cursor.x + 1;
        pin.bottom = cursor.y + 1;
        SetCapture(viewer->window);
        ClipCursor(&pin);
        while (ShowCursor(FALSE) >= 0) {
        }
    } else {
        ClipCursor(NULL);
        if (GetCapture() == viewer->window) {
            ReleaseCapture();
        }
        while (ShowCursor(TRUE) < 0) {
        }
    }
}

/* Radians in a degree. */
#define RADIANS_PER_DEGREE (3.14159265358979323846 / 180.0)

/* The steepest the camera looks up or down, in degrees. */
#define STEEPEST_PITCH 89.0f

/* Prints the window's drawing area and the camera to the console, as
   the options that start the viewer the same way: `--size` with the
   area's width and height, and `--camera` with the camera's position
   and the unit vector it looks along. Each number has 9 significant
   digits, which is enough for the position to read back as the same
   floats, so two runs started with the same line draw the same
   picture. */
static void print_camera(const Viewer *viewer) {

    double yaw = viewer->yaw * RADIANS_PER_DEGREE;
    double pitch = viewer->pitch * RADIANS_PER_DEGREE;

    printf(
        "--size %d %d --camera %.9g %.9g %.9g %.9g %.9g %.9g\n",
        viewer->width,
        viewer->height,
        (double)viewer->position[0],
        (double)viewer->position[1],
        (double)viewer->position[2],
        cos(pitch) * cos(yaw),
        cos(pitch) * sin(yaw),
        -sin(pitch));
    fflush(stdout);
}

/* Reads `text` as a whole finite number into `*value`. Returns 1, or 0
   when it is not one. */
static int read_number(const char *text, double *value) {

    char *end;

    *value = strtod(text, &end);
    return end != text && *end == '\0' && *value == *value &&
           *value <= 1e30 && *value >= -1e30;
}

/* Sets the camera from the 6 numbers of a `--camera` option, `texts`: a
   position, then a vector to look along, of any length but 0. Returns 1,
   or 0 when any is not a finite number or the vector has no length.
   A vector steeper than STEEPEST_PITCH is turned to that pitch. */
static int read_camera(Viewer *viewer, char *const *texts) {

    double values[6];
    double length;
    double down;
    double pitch;
    int i;

    for (i = 0; i < 6; i++) {
        if (!read_number(texts[i], &values[i])) {
            return 0;
        }
    }
    length = sqrt(
        values[3] * values[3] + values[4] * values[4] + values[5] * values[5]);
    if (!(length > 0.0) || length > 1e30) {
        return 0;
    }
    viewer->position[0] = (float)values[0];
    viewer->position[1] = (float)values[1];
    viewer->position[2] = (float)values[2];
    viewer->yaw = (float)(atan2(values[4], values[3]) / RADIANS_PER_DEGREE);
    /* Rounding can carry the ratio a little past 1, where asin has no
       answer. */
    down = -values[5] / length;
    down = down > 1.0 ? 1.0 : down < -1.0 ? -1.0 : down;
    pitch = asin(down) / RADIANS_PER_DEGREE;
    if (pitch > STEEPEST_PITCH) {
        pitch = STEEPEST_PITCH;
    }
    if (pitch < -STEEPEST_PITCH) {
        pitch = -STEEPEST_PITCH;
    }
    viewer->pitch = (float)pitch;
    return 1;
}

/* Acts on a key pressed once: the toggles and Escape. */
static void press_key(Viewer *viewer, WPARAM key) {
    switch (key) {
    case VK_ESCAPE:
        viewer->running = 0;
        break;
    case VK_SPACE:
        viewer->panel_shown = !viewer->panel_shown;
        break;
    case 'L':
        viewer->locked = !viewer->locked;
        if (viewer->locked) {
            viewer->locked_leaf = viewer->camera_leaf;
            memcpy(
                viewer->locked_position,
                viewer->position,
                sizeof viewer->position);
        }
        break;
    case 'F':
        viewer->hidden =
            (HiddenStyle)((viewer->hidden + 1) % HIDDEN_STYLE_COUNT);
        break;
    case 'O':
        viewer->seen_lit = !viewer->seen_lit;
        break;
    case 'T':
        viewer->textured = !viewer->textured;
        break;
    case 'C':
        print_camera(viewer);
        break;
    case 'M':
        viewer->lighting = !viewer->lighting;
        break;
    case 'K':
        viewer->tools = (ToolStyle)((viewer->tools + 1) % TOOL_STYLE_COUNT);
        break;
    case 'X':
        viewer->x_ray = !viewer->x_ray;
        break;
    case 'B':
        viewer->outlines =
            (LeafOutlines)((viewer->outlines + 1) % OUTLINES_STYLE_COUNT);
        break;
    case 'V':
        viewer->visibility_on = !viewer->visibility_on;
        break;
    default:
        break;
    }
}

/* Turns the camera by one raw mouse movement. */
static void read_raw_input(Viewer *viewer, LPARAM handle) {

    RAWINPUT input;
    UINT size = sizeof input;

    if (GetRawInputData(
            (HRAWINPUT)handle,
            RID_INPUT,
            &input,
            &size,
            sizeof(RAWINPUTHEADER)) == (UINT)-1 ||
        input.header.dwType != RIM_TYPEMOUSE || !viewer->captured ||
        (input.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE) != 0) {
        return;
    }
    viewer->yaw -= (float)input.data.mouse.lLastX * MOUSE_DEGREES;
    viewer->pitch += (float)input.data.mouse.lLastY * MOUSE_DEGREES;
    if (viewer->pitch > STEEPEST_PITCH) {
        viewer->pitch = STEEPEST_PITCH;
    }
    if (viewer->pitch < -STEEPEST_PITCH) {
        viewer->pitch = -STEEPEST_PITCH;
    }
    viewer->yaw = (float)fmod(viewer->yaw, 360.0);
}

/* Gives the speed for `notches` notches of the wheel from the start. */
static float speed_at(int notches) {
    return (float)(START_SPEED * pow(SPEED_RATIO, (double)notches));
}

/* Changes the speed by a turn of the wheel of `delta`, in Windows'
   units of 120 a notch, upwards when positive. Wheels that turn in
   smaller steps are counted until they make a whole notch. Notches
   past SPEED_NOTCH_LIMIT either way are dropped, as at the end stop of
   any other control. */
static void turn_wheel(Viewer *viewer, int delta) {

    viewer->wheel_rest += delta;
    while (viewer->wheel_rest >= WHEEL_DELTA) {
        viewer->wheel_rest -= WHEEL_DELTA;
        if (viewer->speed_notches < SPEED_NOTCH_LIMIT) {
            viewer->speed_notches++;
        }
    }
    while (viewer->wheel_rest <= -WHEEL_DELTA) {
        viewer->wheel_rest += WHEEL_DELTA;
        if (viewer->speed_notches > -SPEED_NOTCH_LIMIT) {
            viewer->speed_notches--;
        }
    }
    viewer->speed = speed_at(viewer->speed_notches);
}

/* The window procedure. */
static LRESULT CALLBACK
window_procedure(HWND window, UINT message, WPARAM w, LPARAM l) {

    Viewer *viewer = &viewer_instance;

    switch (message) {
    case WM_INPUT:
        read_raw_input(viewer, l);
        break;
    case WM_LBUTTONDOWN:
        set_captured(viewer, 1);
        return 0;
    case WM_LBUTTONUP:
        set_captured(viewer, 0);
        return 0;
    case WM_CAPTURECHANGED:
        if ((HWND)l != window) {
            set_captured(viewer, 0);
        }
        return 0;
    case WM_KEYDOWN:
        if ((l & (1L << 30)) == 0) {
            press_key(viewer, w);
        }
        return 0;
    case WM_MOUSEWHEEL:
        turn_wheel(viewer, GET_WHEEL_DELTA_WPARAM(w));
        return 0;
    case WM_ACTIVATE:
        if (LOWORD(w) == WA_INACTIVE) {
            set_captured(viewer, 0);
        }
        break;
    case WM_SIZE:
        viewer->width = LOWORD(l);
        viewer->height = HIWORD(l);
        return 0;
    case WM_CLOSE:
        viewer->running = 0;
        return 0;
    default:
        break;
    }
    return DefWindowProcA(window, message, w, l);
}

/* Opens the window, with a drawing area of `width` by `height` pixels,
   and makes an OpenGL context for it. Returns 1, or 0 after saying
   why. Windows may make the area smaller to fit the screen; then the
   console says so. */
static int open_window(
    Viewer *viewer, HINSTANCE instance, int width, int height) {

    WNDCLASSA window_class;
    PIXELFORMATDESCRIPTOR format;
    RAWINPUTDEVICE mouse;
    RECT frame;
    RECT area;
    int chosen;

    memset(&window_class, 0, sizeof window_class);
    window_class.style = CS_OWNDC;
    window_class.lpfnWndProc = window_procedure;
    window_class.hInstance = instance;
    window_class.hCursor = LoadCursor(NULL, IDC_ARROW);
    window_class.lpszClassName = "AurifexVisibilityViewer";
    memset(&format, 0, sizeof format);
    format.nSize = sizeof format;
    format.nVersion = 1;
    format.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    format.iPixelType = PFD_TYPE_RGBA;
    format.cColorBits = 32;
    format.cDepthBits = 24;
    format.iLayerType = PFD_MAIN_PLANE;
    memset(&mouse, 0, sizeof mouse);
    mouse.usUsagePage = 0x01;
    mouse.usUsage = 0x02;
    if (!RegisterClassA(&window_class)) {
        complain("cannot register the window class");
        return 0;
    }
    frame.left = 0;
    frame.top = 0;
    frame.right = width;
    frame.bottom = height;
    AdjustWindowRect(&frame, WS_OVERLAPPEDWINDOW, FALSE);
    viewer->window = CreateWindowExA(
        0,
        window_class.lpszClassName,
        "Visibility viewer",
        WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        frame.right - frame.left,
        frame.bottom - frame.top,
        NULL,
        NULL,
        instance,
        NULL);
    if (viewer->window == NULL) {
        complain("cannot open a window");
        return 0;
    }
    GetClientRect(viewer->window, &area);
    if (area.right != width || area.bottom != height) {
        fprintf(
            stderr,
            "visibility_viewer: the window is %ld by %ld pixels, not %d by "
            "%d, to fit the screen\n",
            (long)area.right,
            (long)area.bottom,
            width,
            height);
    }
    viewer->device = GetDC(viewer->window);
    chosen = ChoosePixelFormat(viewer->device, &format);
    if (chosen == 0 || !SetPixelFormat(viewer->device, chosen, &format)) {
        complain("no pixel format with OpenGL");
        return 0;
    }
    viewer->context = wglCreateContext(viewer->device);
    if (viewer->context == NULL ||
        !wglMakeCurrent(viewer->device, viewer->context)) {
        complain("cannot make an OpenGL context");
        return 0;
    }
    mouse.hwndTarget = viewer->window;
    if (!RegisterRawInputDevices(&mouse, 1, sizeof mouse)) {
        complain("cannot read the mouse");
        return 0;
    }
    return 1;
}

/* Turns on waiting for the screen's refresh, when the driver offers it. */
static void wait_for_refresh(void) {

    typedef BOOL(WINAPI * SwapInterval)(int);
    PROC found = wglGetProcAddress("wglSwapIntervalEXT");

    if (found != NULL) {
        SwapInterval swap_interval;
        memcpy(&swap_interval, &found, sizeof swap_interval);
        swap_interval(1);
    }
}

/* Halves the sides of a picture of red, green, blue and alpha, in
   place, each new pixel the average of the 2 by 2 it covers. A side of
   1 stays 1. Each pixel written lies at or before every pixel still to
   be read, so working in place loses nothing. */
static void halve_picture(unsigned char *pixels, long *width, long *height) {

    long new_width = *width > 1 ? *width / 2 : 1;
    long new_height = *height > 1 ? *height / 2 : 1;
    long across = *width > 1 ? 1 : 0;
    long down = *height > 1 ? *width : 0;
    long x;
    long y;
    int channel;

    for (y = 0; y < new_height; y++) {
        for (x = 0; x < new_width; x++) {
            long from = (2 * y * *width + 2 * x) * 4;
            for (channel = 0; channel < 4; channel++) {
                unsigned int sum = pixels[from + channel] +
                                   pixels[from + across * 4 + channel] +
                                   pixels[from + down * 4 + channel] +
                                   pixels[from + (down + across) * 4 + channel];
                pixels[(y * new_width + x) * 4 + channel] =
                    (unsigned char)((sum + 2) / 4);
            }
        }
    }
    *width = new_width;
    *height = new_height;
}

/* Uploads one texture's picture and every smaller copy down to 1 pixel,
   so that it does not shimmer far away. Returns its OpenGL name. */
static GLuint upload_texture(const WorldTexture *texture) {

    size_t length = (size_t)(texture->width * texture->height * 4);
    unsigned char *level = allocate(length, 1);
    long width = texture->width;
    long height = texture->height;
    GLint number = 0;
    GLuint name;

    memcpy(level, texture->pixels, length);
    glGenTextures(1, &name);
    glBindTexture(GL_TEXTURE_2D, name);
    for (;;) {
        glTexImage2D(
            GL_TEXTURE_2D,
            number,
            GL_RGBA8,
            (GLsizei)width,
            (GLsizei)height,
            0,
            GL_RGBA,
            GL_UNSIGNED_BYTE,
            level);
        if (width == 1 && height == 1) {
            break;
        }
        halve_picture(level, &width, &height);
        number++;
    }
    free(level);
    glTexParameteri(
        GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    return name;
}

/* Uploads the packed light-maps and every texture that has a picture,
   and makes the font for the readout. */
static void prepare_drawing(Viewer *viewer) {

    const World *world = &viewer->world;
    GLint largest = 0;
    HFONT font;
    TEXTMETRICA metrics;
    long texture;

    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &largest);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    viewer->texture_names = allocate(
        (size_t)world->file->texture_count, sizeof *viewer->texture_names);
    for (texture = 0; texture < world->file->texture_count; texture++) {
        const WorldTexture *picture = &world->textures[texture];
        if (picture->pixels != NULL && picture->width <= largest &&
            picture->height <= largest) {
            viewer->texture_names[texture] = upload_texture(picture);
        }
    }
    viewer->lit_available = viewer->world.light_pixels != NULL &&
                            viewer->world.light_side <= largest;
    if (viewer->lit_available) {
        glGenTextures(1, &viewer->light_texture);
        glBindTexture(GL_TEXTURE_2D, viewer->light_texture);
        glTexImage2D(
            GL_TEXTURE_2D,
            0,
            GL_RGB8,
            (GLsizei)viewer->world.light_side,
            (GLsizei)viewer->world.light_side,
            0,
            GL_RGB,
            GL_UNSIGNED_BYTE,
            viewer->world.light_pixels);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(
            GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, VIEWER_GL_CLAMP_TO_EDGE);
        glTexParameteri(
            GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, VIEWER_GL_CLAMP_TO_EDGE);
    }
    viewer->text_scale = (float)GetDeviceCaps(
        viewer->device, LOGPIXELSY) / 96.0f;
    if (viewer->text_scale < 1.0f) {
        viewer->text_scale = 1.0f;
    }
    font = CreateFontA(
        -scaled(viewer, FONT_HEIGHT),
        0,
        0,
        0,
        FW_NORMAL,
        FALSE,
        FALSE,
        FALSE,
        ANSI_CHARSET,
        OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS,
        ANTIALIASED_QUALITY,
        FIXED_PITCH | FF_MODERN,
        "Consolas");
    SelectObject(viewer->device, font);
    GetTextMetricsA(viewer->device, &metrics);
    viewer->character_width = (int)metrics.tmAveCharWidth;
    viewer->font_lists = glGenLists(96);
    wglUseFontBitmapsA(viewer->device, 32, 96, viewer->font_lists);
}

/* Moves the camera for one frame of `seconds`, from the keys held. */
static void fly(Viewer *viewer, float seconds) {

    double yaw = viewer->yaw * RADIANS_PER_DEGREE;
    double pitch = viewer->pitch * RADIANS_PER_DEGREE;
    float forward[3];
    float right[3];
    float move[3] = { 0.0f, 0.0f, 0.0f };
    float length;
    float step;
    int axis;

    if (GetForegroundWindow() != viewer->window) {
        return;
    }
    forward[0] = (float)(cos(pitch) * cos(yaw));
    forward[1] = (float)(cos(pitch) * sin(yaw));
    forward[2] = (float)-sin(pitch);
    right[0] = (float)sin(yaw);
    right[1] = (float)-cos(yaw);
    right[2] = 0.0f;
    for (axis = 0; axis < 3; axis++) {
        if (GetAsyncKeyState('W') < 0) {
            move[axis] += forward[axis];
        }
        if (GetAsyncKeyState('S') < 0) {
            move[axis] -= forward[axis];
        }
        if (GetAsyncKeyState('D') < 0) {
            move[axis] += right[axis];
        }
        if (GetAsyncKeyState('A') < 0) {
            move[axis] -= right[axis];
        }
    }
    if (GetAsyncKeyState('E') < 0) {
        move[2] += 1.0f;
    }
    if (GetAsyncKeyState('Q') < 0 || GetAsyncKeyState(VK_CONTROL) < 0) {
        move[2] -= 1.0f;
    }
    length = (float)sqrt(
        move[0] * move[0] + move[1] * move[1] + move[2] * move[2]);
    if (length < 0.001f) {
        return;
    }
    step = viewer->speed * seconds / length;
    if (GetAsyncKeyState(VK_SHIFT) < 0) {
        step *= FAST_FACTOR;
    }
    for (axis = 0; axis < 3; axis++) {
        viewer->position[axis] += move[axis] * step;
    }
}

/* Which coordinates `send_face` sends with each point. */
typedef enum Coordinates {
    COORDINATES_NONE,
    COORDINATES_TEXTURE,
    COORDINATES_LIGHT
} Coordinates;

/* Sends the points of face `face` to OpenGL, as a fan or as a loop,
   with the `coordinates` asked for. */
static void send_face(const World *world, long face, Coordinates coordinates) {

    const WorldFace *record = &world->faces[face];
    long i;

    for (i = 0; i < record->point_count; i++) {
        const WorldPoint *point = &world->points[record->first_point + i];
        if (coordinates == COORDINATES_TEXTURE) {
            glTexCoord2fv(point->texture);
        } else if (coordinates == COORDINATES_LIGHT) {
            glTexCoord2fv(point->light);
        }
        glVertex3fv(point->position);
    }
}

/* Says whether face `face` counts as seen, given the visibility switch. */
static int face_seen(const Viewer *viewer, long face) {
    return !viewer->visibility_on || viewer->world.face_visible[face];
}

/* Says whether the game leaves face `face` undrawn: a face with a tool
   texture, or a face of a brush entity the game draws with an amount of
   0. Such faces are drawn as the tool style says. */
static int face_game_hidden(const Viewer *viewer, long face) {

    const WorldFace *record = &viewer->world.faces[face];

    return record->tool || record->opacity <= 0.0f;
}

/* Says whether face `face` is drawn at all, given the tool style. */
static int face_shown(const Viewer *viewer, long face) {
    return !face_game_hidden(viewer, face) || viewer->tools != TOOL_INVISIBLE;
}

/* Says whether face `face` is seen and drawn solid. */
static int face_solid(const Viewer *viewer, long face) {

    const WorldFace *record = &viewer->world.faces[face];

    if (!face_seen(viewer, face)) {
        return 0;
    }
    if (face_game_hidden(viewer, face)) {
        return viewer->tools == TOOL_SOLID;
    }
    return record->opacity >= 1.0f && !record->additive;
}

/* Outlines the seen faces: every face the engine would draw from the
   leaf, through walls, as Half-Life's `gl_wireframe 2` shows them. */
static void outline_seen_faces(const Viewer *viewer) {

    const World *world = &viewer->world;
    long face;

    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0.85f, 0.95f, 0.85f, 0.7f);
    for (face = 0; face < world->file->face_count; face++) {
        if (face_seen(viewer, face) && face_shown(viewer, face)) {
            glBegin(GL_LINE_LOOP);
            send_face(world, face, COORDINATES_NONE);
            glEnd();
        }
    }
    glDisable(GL_BLEND);
}

/* Solid faces

   OpenGL 1.1 draws one texture at a time, so a textured, lit face is
   drawn twice, as Quake's renderer does without multitexturing: first
   with its texture, then with its light-map multiplied in, through
   blending, where the depth test finds the same face in front. Three
   passes draw every solid face: textured faces, then light-maps, then
   plain faces in flat grey or sky blue. */

/* Gives the OpenGL name of the texture face `face` is drawn with, or 0
   when it is drawn without one. */
static GLuint face_texture(const Viewer *viewer, long face) {

    long texture = viewer->world.faces[face].texture;

    if (!viewer->textured || texture < 0) {
        return 0;
    }
    return viewer->texture_names[texture];
}

/* Says whether face `face` is drawn with a light-map. */
static int face_lit(const Viewer *viewer, long face) {
    return viewer->lit_available && viewer->lighting &&
           viewer->world.faces[face].kind == WORLD_FACE_LIT;
}

/* Draws the seen faces that have a texture, in texture order. A lit
   face's texture is drawn at full brightness, for its light-map to
   darken, and so is every face's when lighting is off; otherwise an
   unlit face's is shaded like a plain face. Pixels of a see-through
   texture are left out. */
static void draw_textured_faces(const Viewer *viewer) {

    const World *world = &viewer->world;
    GLuint bound = 0;
    long i;

    glEnable(GL_TEXTURE_2D);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glEnable(GL_ALPHA_TEST);
    glAlphaFunc(GL_GREATER, 0.5f);
    for (i = 0; i < world->file->face_count; i++) {
        long face = world->face_order[i];
        GLuint name = face_texture(viewer, face);
        float shade = world->faces[face].shade;
        if (name == 0 || !face_solid(viewer, face)) {
            continue;
        }
        if (name != bound) {
            glBindTexture(GL_TEXTURE_2D, name);
            bound = name;
        }
        if (face_lit(viewer, face) || !viewer->lighting) {
            glColor3f(1.0f, 1.0f, 1.0f);
        } else {
            glColor3f(shade, shade, shade);
        }
        glBegin(GL_TRIANGLE_FAN);
        send_face(world, face, COORDINATES_TEXTURE);
        glEnd();
    }
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_TEXTURE_2D);
}

/* Draws the light-maps of the seen lit faces: as they are on a face
   with no texture, and multiplied into the texture on a face with
   one. */
static void draw_light_maps(const Viewer *viewer) {

    const World *world = &viewer->world;
    long face;

    if (!viewer->lit_available) {
        return;
    }
    glEnable(GL_TEXTURE_2D);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
    glBindTexture(GL_TEXTURE_2D, viewer->light_texture);
    for (face = 0; face < world->file->face_count; face++) {
        if (face_lit(viewer, face) && face_solid(viewer, face) &&
            face_texture(viewer, face) == 0) {
            glBegin(GL_TRIANGLE_FAN);
            send_face(world, face, COORDINATES_LIGHT);
            glEnd();
        }
    }
    glEnable(GL_BLEND);
    glBlendFunc(GL_ZERO, GL_SRC_COLOR);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_FALSE);
    for (face = 0; face < world->file->face_count; face++) {
        if (face_lit(viewer, face) && face_solid(viewer, face) &&
            face_texture(viewer, face) != 0) {
            glBegin(GL_TRIANGLE_FAN);
            send_face(world, face, COORDINATES_LIGHT);
            glEnd();
        }
    }
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LESS);
    glDisable(GL_BLEND);
    glDisable(GL_TEXTURE_2D);
}

/* How strongly a see-through tool face is drawn, 0 to 1. */
#define TOOL_OPACITY 0.3f

/* Draws the seen faces that are shown but not solid, unlit, with their
   textures when they have them, over the solid faces, which hide them
   where they are in front: faces of entities the game draws
   see-through or added on, at their entity's strength, and the faces
   the game leaves undrawn when the tool style is see-through, at
   TOOL_OPACITY. They do not hide each other or
   what is drawn after them. Such a face often lies in the plane of a
   solid one, such as a trigger on a floor, so each is pulled a little
   towards the camera; without that, which of the two shows would
   change with every small move of the camera. */
static void draw_see_through_faces(const Viewer *viewer) {

    const World *world = &viewer->world;
    long face;

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(-1.0f, -2.0f);
    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    for (face = 0; face < world->file->face_count; face++) {
        const WorldFace *record = &world->faces[face];
        GLuint name = face_texture(viewer, face);
        int hidden = face_game_hidden(viewer, face);
        float opacity = hidden ? TOOL_OPACITY : record->opacity;
        if (!face_seen(viewer, face) || !face_shown(viewer, face) ||
            face_solid(viewer, face)) {
            continue;
        }
        if (record->additive && !hidden) {
            glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        } else {
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        }
        if (name != 0) {
            glEnable(GL_TEXTURE_2D);
            glBindTexture(GL_TEXTURE_2D, name);
            glColor4f(1.0f, 1.0f, 1.0f, opacity);
        } else {
            glDisable(GL_TEXTURE_2D);
            glColor4f(0.9f, 0.6f, 0.2f, opacity);
        }
        glBegin(GL_TRIANGLE_FAN);
        send_face(world, face, COORDINATES_TEXTURE);
        glEnd();
    }
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_BLEND);
    glDisable(GL_POLYGON_OFFSET_FILL);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);
}

/* Draws the seen faces solid, textured and lit as far as each can be,
   then the see-through ones. Outlines them instead when they are not
   to be drawn solid. */
static void draw_seen_faces(const Viewer *viewer) {

    const World *world = &viewer->world;
    long face;

    if (!viewer->seen_lit) {
        outline_seen_faces(viewer);
        return;
    }
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    draw_textured_faces(viewer);
    draw_light_maps(viewer);
    for (face = 0; face < world->file->face_count; face++) {
        const WorldFace *record = &world->faces[face];
        if (!face_solid(viewer, face) || face_lit(viewer, face) ||
            face_texture(viewer, face) != 0) {
            continue;
        }
        if (record->kind == WORLD_FACE_SKY) {
            glColor3f(0.45f, 0.65f, 0.9f);
        } else {
            glColor3f(record->shade, record->shade, record->shade * 0.95f);
        }
        glBegin(GL_TRIANGLE_FAN);
        send_face(world, face, COORDINATES_NONE);
        glEnd();
    }
    draw_see_through_faces(viewer);
}

/* Draws the faces that cannot be seen in the chosen style. With x-ray
   on they show through the seen faces; otherwise those hide them. */
static void draw_hidden_faces(const Viewer *viewer) {

    const World *world = &viewer->world;
    long face;

    if (!viewer->visibility_on || viewer->hidden == HIDDEN_NOT_DRAWN) {
        return;
    }
    if (viewer->x_ray) {
        glDisable(GL_DEPTH_TEST);
    } else {
        glEnable(GL_DEPTH_TEST);
    }
    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    for (face = 0; face < world->file->face_count; face++) {
        if (world->face_visible[face] || !face_shown(viewer, face)) {
            continue;
        }
        if (viewer->hidden == HIDDEN_WIREFRAME) {
            glColor4f(0.4f, 0.55f, 0.75f, 0.45f);
            glBegin(GL_LINE_LOOP);
        } else {
            glColor4f(0.6f, 0.65f, 0.8f, 0.12f);
            glBegin(GL_TRIANGLE_FAN);
        }
        send_face(world, face, COORDINATES_NONE);
        glEnd();
    }
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

/* Draws the box from `low` to `high` as lines. */
static void draw_box(const float low[3], const float high[3]) {

    int axis;
    int corner;

    glBegin(GL_LINES);
    /* Each of the 12 edges joins a corner to the one that differs from
       it in one axis; taking only corners where that axis is low counts
       each edge once. */
    for (corner = 0; corner < 8; corner++) {
        float from[3];
        for (axis = 0; axis < 3; axis++) {
            from[axis] = (corner & (1 << axis)) ? high[axis] : low[axis];
        }
        for (axis = 0; axis < 3; axis++) {
            if ((corner & (1 << axis)) == 0) {
                float to[3];
                to[0] = from[0];
                to[1] = from[1];
                to[2] = from[2];
                to[axis] = high[axis];
                glVertex3fv(from);
                glVertex3fv(to);
            }
        }
    }
    glEnd();
}

/* Draws the box of leaf `leaf` as lines. */
static void draw_leaf_box(const World *world, long leaf) {

    const HalfLifeBspLeaf *record;
    float low[3];
    float high[3];
    int axis;

    if (leaf <= 0 || leaf >= world->file->leaf_count) {
        return;
    }
    record = &world->file->leaves[leaf];
    for (axis = 0; axis < 3; axis++) {
        low[axis] = (float)record->mins[axis];
        high[axis] = (float)record->maxs[axis];
    }
    draw_box(low, high);
}

/* Half the side of a marker's box, in map units. */
#define MARKER_HALF_SIDE 12.0f

/* Draws an orange box at each entity that places a model or a sprite,
   hidden behind solid faces, when its leaf is seen. Markers follow the
   tool style: they are left out when it is invisible. */
static void draw_markers(const Viewer *viewer) {

    const World *world = &viewer->world;
    long i;

    if (viewer->tools == TOOL_INVISIBLE) {
        return;
    }
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glLineWidth(2.0f);
    glColor3f(1.0f, 0.55f, 0.1f);
    for (i = 0; i < world->marker_count; i++) {
        const float *at = world->markers + i * 3;
        long leaf = world->marker_leaves[i];
        float low[3];
        float high[3];
        int axis;
        if (viewer->visibility_on && !world->leaf_visible[leaf]) {
            continue;
        }
        for (axis = 0; axis < 3; axis++) {
            low[axis] = at[axis] - MARKER_HALF_SIDE;
            high[axis] = at[axis] + MARKER_HALF_SIDE;
        }
        draw_box(low, high);
    }
    glLineWidth(1.0f);
    glDepthMask(GL_TRUE);
}

/* Outlines the faces seen in leaf `leaf`, which bound it. */
static void draw_leaf_faces(const World *world, long leaf) {

    const HalfLifeBspFile *file = world->file;
    const HalfLifeBspLeaf *record;
    unsigned long i;

    if (leaf <= 0 || leaf >= file->leaf_count) {
        return;
    }
    record = &file->leaves[leaf];
    for (i = 0; i < record->marksurface_count; i++) {
        unsigned long mark = record->first_marksurface + i;
        unsigned int face;
        if (mark >= (unsigned long)file->marksurface_count) {
            break;
        }
        face = file->marksurfaces[mark];
        if (face < (unsigned int)file->face_count) {
            glBegin(GL_LINE_LOOP);
            send_face(world, (long)face, COORDINATES_NONE);
            glEnd();
        }
    }
}

/* Draws a small cross of three lines at `at`. */
static void draw_marker(const float at[3], float size) {

    int axis;

    glBegin(GL_LINES);
    for (axis = 0; axis < 3; axis++) {
        float from[3];
        float to[3];
        memcpy(from, at, sizeof from);
        memcpy(to, at, sizeof to);
        from[axis] -= size;
        to[axis] += size;
        glVertex3fv(from);
        glVertex3fv(to);
    }
    glEnd();
}

/* Draws the leaf outlines the viewer is set to: the seen leaves' boxes,
   the camera's leaf in yellow, and, when locked, the locked leaf and
   point in magenta. They show through everything. */
static void draw_outlines(const Viewer *viewer) {

    const World *world = &viewer->world;
    long leaf;

    if (viewer->outlines == OUTLINES_NONE) {
        return;
    }
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    if (viewer->outlines == OUTLINES_SEEN_LEAVES) {
        glLineWidth(1.0f);
        glColor4f(0.2f, 0.9f, 0.8f, 0.35f);
        for (leaf = 1; leaf < world->file->leaf_count; leaf++) {
            if (world->leaf_visible[leaf]) {
                draw_leaf_box(world, leaf);
            }
        }
    }
    glLineWidth(2.0f);
    glColor4f(1.0f, 0.9f, 0.2f, 0.9f);
    draw_leaf_box(world, viewer->camera_leaf);
    glColor4f(1.0f, 0.9f, 0.2f, 0.5f);
    draw_leaf_faces(world, viewer->camera_leaf);
    if (viewer->locked) {
        glColor4f(1.0f, 0.3f, 0.9f, 0.9f);
        draw_leaf_box(world, viewer->locked_leaf);
        draw_marker(viewer->locked_position, 16.0f);
        glColor4f(1.0f, 0.3f, 0.9f, 0.5f);
        draw_leaf_faces(world, viewer->locked_leaf);
    }
    glLineWidth(1.0f);
    glDisable(GL_BLEND);
}

/* The readout and the panel

   The readout is a band across the top with 2 lines about the leaf and
   what it sees. The panel, below it on the left, lists every control
   with what it is set to; Space shows and hides it, and it is shown
   when the viewer starts. */

/* The room for one line of text, in bytes. Each line written is
   shorter, whatever numbers it holds. */
#define LINE_ROOM 256

/* The most lines the panel has. */
#define PANEL_LINE_LIMIT 20


/* Writes the readout's 2 lines into `lines`. */
static void write_readout(const Viewer *viewer, char lines[][LINE_ROOM]) {

    const World *world = &viewer->world;

    if (viewer->locked) {
        sprintf(
            lines[0],
            "Leaf %ld of %ld   LOCKED to leaf %ld",
            viewer->camera_leaf,
            world->file->leaf_count - 1,
            viewer->locked_leaf);
    } else {
        sprintf(
            lines[0],
            "Leaf %ld of %ld   not locked",
            viewer->camera_leaf,
            world->file->leaf_count - 1);
    }
    if (!viewer->visibility_on) {
        sprintf(
            lines[1],
            "Visibility off: all %ld faces drawn (leaf %ld sees %ld of them)",
            world->file->face_count,
            viewer->seen_leaf,
            world->visible_face_count);
    } else if (world->everything_visible) {
        sprintf(
            lines[1],
            "Leaf %ld has no visibility row: all %ld leaves, %ld of %ld faces",
            viewer->seen_leaf,
            world->visible_leaf_count,
            world->visible_face_count,
            world->file->face_count);
    } else {
        sprintf(
            lines[1],
            "Seen from leaf %ld: %ld leaves, %ld of %ld faces",
            viewer->seen_leaf,
            world->visible_leaf_count,
            world->visible_face_count,
            world->file->face_count);
    }
}

/* Writes the panel's lines into `lines`, which has room for
   PANEL_LINE_LIMIT. Returns how many there are. */
static int write_panel(const Viewer *viewer, char lines[][LINE_ROOM]) {

    static const char *const hidden_names[] = {
        "not drawn", "wireframe", "faded"
    };
    static const char *const tool_names[] = {
        "solid", "transparent", "invisible"
    };
    static const char *const outline_names[] = {
        "seen leaves", "camera's leaf", "none"
    };
    const World *world = &viewer->world;
    int count = 0;

    strcpy(lines[count++], "Space      show or hide this panel");
    strcpy(lines[count++], "");
    strcpy(lines[count++], "Left drag  look around");
    strcpy(lines[count++], "W A S D    fly forward, left, back, right");
    strcpy(lines[count++], "E, Q       fly up, down");
    strcpy(lines[count++], "Shift      fly 3 times as fast");
    sprintf(
        lines[count++],
        "Wheel      speed: %.0f units a second",
        (double)viewer->speed);
    strcpy(lines[count++], "");
    if (viewer->locked) {
        sprintf(
            lines[count++],
            "L          lock: to leaf %ld",
            viewer->locked_leaf);
    } else {
        strcpy(lines[count++], "L          lock: off");
    }
    sprintf(
        lines[count++],
        "V          visibility: %s",
        viewer->visibility_on ? "on" : "off");
    sprintf(
        lines[count++],
        "O          seen faces: %s",
        viewer->seen_lit ? "solid" : "outlined");
    sprintf(
        lines[count++],
        "T          textures: %s, %ld of %ld found",
        viewer->textured ? "on" : "off",
        world->textures_found,
        world->texture_count);
    if (!viewer->lit_available) {
        strcpy(lines[count++], "M          lighting: none in this map");
    } else {
        sprintf(
            lines[count++],
            "M          lighting: %s",
            viewer->lighting ? "light-maps" : "full brightness");
    }
    sprintf(
        lines[count++],
        "K          what the game hides: %s",
        tool_names[viewer->tools]);
    sprintf(
        lines[count++],
        "F          hidden faces: %s",
        hidden_names[viewer->hidden]);
    sprintf(
        lines[count++], "X          x-ray: %s", viewer->x_ray ? "on" : "off");
    sprintf(
        lines[count++],
        "B          leaf outlines: %s",
        outline_names[viewer->outlines]);
    strcpy(lines[count++], "C          print size and camera to the console");
    strcpy(lines[count++], "Esc        quit");
    return count;
}

/* Draws a dark box from (`left`, `top`) to (`right`, `bottom`), in
   pixels from the window's top left corner. */
static void draw_dark_box(int left, int top, int right, int bottom) {

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0.0f, 0.0f, 0.0f, 0.6f);
    glBegin(GL_QUADS);
    glVertex2i(left, top);
    glVertex2i(right, top);
    glVertex2i(right, bottom);
    glVertex2i(left, bottom);
    glEnd();
    glDisable(GL_BLEND);
}

/* Draws `text` with its first line's base at (`x`, `y`), in pixels from
   the window's top left corner. */
static void draw_text(const Viewer *viewer, int x, int y, const char *text) {

    glListBase(viewer->font_lists - 32);
    glRasterPos2i(x, y);
    glCallLists((GLsizei)strlen(text), GL_UNSIGNED_BYTE, text);
}

/* Draws the readout across the top, and the panel below it when it is
   shown. */
static void draw_readout(const Viewer *viewer) {

    char lines[PANEL_LINE_LIMIT][LINE_ROOM];
    int line_height = scaled(viewer, LINE_HEIGHT);
    int margin = scaled(viewer, TEXT_MARGIN);
    int drop = scaled(viewer, TEXT_DROP);
    int band = 2 * line_height + 2 * margin;
    int count;
    int widest = 0;
    int line;

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0.0, viewer->width, viewer->height, 0.0, -1.0, 1.0);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    write_readout(viewer, lines);
    draw_dark_box(0, 0, viewer->width, band);
    for (line = 0; line < 2; line++) {
        if (line == 0 && viewer->locked) {
            glColor3f(1.0f, 0.5f, 0.95f);
        } else {
            glColor3f(1.0f, 1.0f, 1.0f);
        }
        draw_text(
            viewer,
            margin,
            margin + (line + 1) * line_height - drop,
            lines[line]);
    }
    if (!viewer->panel_shown) {
        return;
    }
    count = write_panel(viewer, lines);
    for (line = 0; line < count; line++) {
        int width = (int)strlen(lines[line]) * viewer->character_width;
        if (width > widest) {
            widest = width;
        }
    }
    draw_dark_box(
        margin,
        band + margin,
        3 * margin + widest,
        band + 3 * margin + count * line_height);
    for (line = 0; line < count; line++) {
        if (line == 0) {
            glColor3f(1.0f, 0.9f, 0.4f);
        } else {
            glColor3f(0.9f, 0.9f, 0.9f);
        }
        draw_text(
            viewer,
            2 * margin,
            band + 2 * margin + (line + 1) * line_height - drop,
            lines[line]);
    }
}

/* Draws one frame. */
static void draw(const Viewer *viewer) {

    double aspect =
        viewer->height > 0 ? (double)viewer->width / viewer->height : 1.0;
    double across = NEAR_PLANE * tan(FIELD_OF_VIEW * RADIANS_PER_DEGREE / 2.0);
    double up = across / aspect;

    glViewport(0, 0, viewer->width, viewer->height);
    glClearColor(0.06f, 0.07f, 0.09f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glFrustum(-across, across, -up, up, NEAR_PLANE, FAR_PLANE);
    /* The map's axes, z up, turned to OpenGL's, as Quake's R_SetupGL
       does: x forward, y left, z up. */
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glRotatef(-90.0f, 1.0f, 0.0f, 0.0f);
    glRotatef(90.0f, 0.0f, 0.0f, 1.0f);
    glRotatef(-viewer->pitch, 0.0f, 1.0f, 0.0f);
    glRotatef(-viewer->yaw, 0.0f, 0.0f, 1.0f);
    glTranslatef(
        -viewer->position[0], -viewer->position[1], -viewer->position[2]);
    draw_seen_faces(viewer);
    draw_markers(viewer);
    draw_hidden_faces(viewer);
    draw_outlines(viewer);
    draw_readout(viewer);
}

/* Rewrites the window title with the readout's first two lines. */
static void write_title(const Viewer *viewer) {

    char title[512];

    sprintf(
        title,
        "%.300s - leaf %ld - %ld leaves, %ld faces visible%s",
        viewer->map_name,
        viewer->seen_leaf,
        viewer->world.visible_leaf_count,
        viewer->world.visible_face_count,
        viewer->locked ? " - LOCKED" : "");
    SetWindowTextA(viewer->window, title);
}

/* Runs one frame: time, movement, visibility, drawing. */
static void run_frame(Viewer *viewer) {

    LARGE_INTEGER now;
    double seconds;
    long seen;

    QueryPerformanceCounter(&now);
    seconds = (double)(now.QuadPart - viewer->last_clock.QuadPart) /
              viewer->clock_frequency;
    viewer->last_clock = now;
    if (seconds > 0.1) {
        seconds = 0.1;
    }
    fly(viewer, (float)seconds);
    viewer->camera_leaf = world_find_leaf(&viewer->world, viewer->position);
    seen = viewer->locked ? viewer->locked_leaf : viewer->camera_leaf;
    if (seen != viewer->seen_leaf) {
        viewer->seen_leaf = seen;
        world_see_from(&viewer->world, seen);
    }
    draw(viewer);
    SwapBuffers(viewer->device);
    viewer->title_timer -= seconds;
    if (viewer->title_timer <= 0.0) {
        viewer->title_timer = TITLE_INTERVAL;
        write_title(viewer);
    }
}

/* The drawing area's sides when `--size` is not given, and the largest
   side `--size` takes, in pixels. */
#define DEFAULT_WIDTH 1280
#define DEFAULT_HEIGHT 800
#define LARGEST_SIDE 16384

/* What the viewer was started with, after the map's path. */
typedef struct Options {
    /* The WAD folders, `folder_count` of them, in the order given. */
    char **folders;
    int folder_count;
    /* The drawing area's sides, in pixels. */
    int width;
    int height;
    /* 1 when `--camera` set the camera. */
    int camera_given;
} Options;

/* Reads `text` as a whole number of pixels, 1 to LARGEST_SIDE, into
   `*side`. Returns 1, or 0 when it is not one. */
static int read_side(const char *text, int *side) {

    double value;

    if (!read_number(text, &value) || value != floor(value) || value < 1.0 ||
        value > LARGEST_SIDE) {
        return 0;
    }
    *side = (int)value;
    return 1;
}

/* Reads the `count` arguments after the map's path, `texts`, into
   `options`, and sets the camera when `--camera` is among them. Returns
   1, or 0 after saying on the console what is wrong. `options->folders`
   is to be freed by the caller, either way. */
static int read_options(
    Viewer *viewer, char **texts, int count, Options *options) {

    int i;

    options->folders = allocate((size_t)count, sizeof *options->folders);
    options->folder_count = 0;
    options->width = DEFAULT_WIDTH;
    options->height = DEFAULT_HEIGHT;
    options->camera_given = 0;
    for (i = 0; i < count; i++) {
        if (strcmp(texts[i], "--size") == 0) {
            if (i + 2 >= count || !read_side(texts[i + 1], &options->width) ||
                !read_side(texts[i + 2], &options->height)) {
                fprintf(
                    stderr,
                    "visibility_viewer: --size needs a width and a height, "
                    "each a whole number of pixels from 1 to %d\n",
                    LARGEST_SIDE);
                return 0;
            }
            i += 2;
        } else if (strcmp(texts[i], "--camera") == 0) {
            if (i + 6 >= count || !read_camera(viewer, texts + i + 1)) {
                fprintf(
                    stderr,
                    "visibility_viewer: --camera needs 6 numbers: a "
                    "position X Y Z, then a direction I J K that is not 0\n");
                return 0;
            }
            options->camera_given = 1;
            i += 6;
        } else {
            options->folders[options->folder_count++] = texts[i];
        }
    }
    return 1;
}

int main(int argument_count, char **arguments) {

    Viewer *viewer = &viewer_instance;
    char message[WORLD_MESSAGE_ROOM];
    Options options;
    LARGE_INTEGER frequency;
    MSG event;
    long texture;
    int loaded;

    if (argument_count < 2) {
        fprintf(
            stderr,
            "usage: visibility_viewer MAP.bsp [--size WIDTH HEIGHT] "
            "[--camera X Y Z I J K] [WAD_FOLDER ...]\n");
        return EXIT_FAILURE;
    }
    /* Without this, Windows would stretch the picture on a screen
       scaled above 100%, so `--size` would not be the picture's size in
       pixels and screenshots would not be what was drawn. */
    SetProcessDPIAware();
    if (!read_options(viewer, arguments + 2, argument_count - 2, &options)) {
        free(options.folders);
        return EXIT_FAILURE;
    }
    loaded = world_load(
        &viewer->world,
        arguments[1],
        options.folders,
        options.folder_count,
        message);
    free(options.folders);
    if (!loaded) {
        complain(message);
        return EXIT_FAILURE;
    }
    viewer->map_name = base_name(arguments[1]);
    if (!options.camera_given) {
        memcpy(viewer->position, viewer->world.start, sizeof viewer->position);
    }
    viewer->speed = speed_at(0);
    viewer->visibility_on = 1;
    viewer->x_ray = 1;
    viewer->seen_lit = 1;
    viewer->textured = 1;
    viewer->panel_shown = 1;
    viewer->lighting = 1;
    viewer->tools = TOOL_TRANSPARENT;
    viewer->outlines = OUTLINES_SEEN_LEAVES;
    viewer->seen_leaf = -1;
    viewer->running = 1;
    viewer->width = options.width;
    viewer->height = options.height;
    if (!open_window(
            viewer, GetModuleHandleA(NULL), options.width, options.height)) {
        world_free(&viewer->world);
        return EXIT_FAILURE;
    }
    wait_for_refresh();
    prepare_drawing(viewer);
    QueryPerformanceFrequency(&frequency);
    viewer->clock_frequency = (double)frequency.QuadPart;
    QueryPerformanceCounter(&viewer->last_clock);
    printf(
        "%s: %ld faces, %ld leaves, light-maps %s (%ld pixels a side)\n"
        "%ld of %ld WAD files found, %ld of %ld textures found\n",
        viewer->map_name,
        viewer->world.file->face_count,
        viewer->world.file->leaf_count,
        viewer->lit_available ? "packed" : "not used",
        viewer->world.light_side,
        viewer->world.wads_found,
        viewer->world.wads_named,
        viewer->world.textures_found,
        viewer->world.texture_count);
    if (viewer->world.quake) {
        printf(
            "Quake map, palette %s\n",
            viewer->world.palette_found
                ? "found"
                : "not found, so no textures");
    }
    fflush(stdout);
    while (viewer->running) {
        while (PeekMessageA(&event, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&event);
            DispatchMessageA(&event);
        }
        if (viewer->running) {
            run_frame(viewer);
        }
    }
    set_captured(viewer, 0);
    for (texture = 0; texture < viewer->world.file->texture_count; texture++) {
        if (viewer->texture_names[texture] != 0) {
            glDeleteTextures(1, &viewer->texture_names[texture]);
        }
    }
    free(viewer->texture_names);
    wglMakeCurrent(NULL, NULL);
    wglDeleteContext(viewer->context);
    ReleaseDC(viewer->window, viewer->device);
    DestroyWindow(viewer->window);
    world_free(&viewer->world);
    return EXIT_SUCCESS;
}
