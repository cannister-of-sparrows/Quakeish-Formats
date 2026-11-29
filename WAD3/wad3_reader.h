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

/* wad3_reader.h: a reference reader for Half-Life WAD3 archives.

   This header reads a whole WAD3 `.wad` file, already in memory, into
   plain structs: the header, the directory, and every entry by its
   type. Textures and spray logos are read with their four pictures,
   pictures with their pixels, and fonts with their 256 characters and
   their picture, each with its colours. An entry of any other type is
   kept as raw bytes. It reads only; it has no writer. Every number in
   the file is little-endian, with no padding between fields. The
   structs hold the fields in the order the file holds them.

   To use it, write

       #define WAD3_READER_IMPLEMENTATION
       #include "wad3_reader.h"

   in exactly one C file. Every other file includes the header without
   the define, and gets only the declarations. Then call `wad3_read`
   with the file's bytes, look at the `Wad3File` it returns, and give it
   to `wad3_free` when done.

   A name is 16 bytes: the name, a zero, and then whatever the writing
   tool's memory held. A name may fill all 16 bytes with no zero, so it
   is not always a C string. The reader keeps every name as its 16
   bytes.

   The reader checks every offset, count and length against the bytes
   there before it reads or allocates anything, and never reads past
   the end of the buffer or of an entry. It refuses a file whose
   structure is damaged: a magic other than `WAD3`, a directory or an
   entry that runs past the end of the file, an entry whose two lengths
   differ or that is compressed, and an entry whose fields place its
   pictures or colours past its end. It keeps the values of fields as
   they are, and does not refuse a value outside its usual range: a
   texture's width need not be a multiple of 16, and a colour count need
   not be 256. 256 colours always follow the count, and the bytes after
   them, to the end of the entry, are kept as padding.

   It assumes 8-bit bytes. Numbers are decoded from the file byte by
   byte, so the host's byte order does not matter. Memory comes from
   `malloc` and goes back through `free`. The reader holds no state
   between calls, so separate calls may run on separate threads. */

#ifndef WAD3_READER_H
#define WAD3_READER_H

/* The first 12 bytes of the file. `magic` is `WAD3`, with no zero. */
typedef struct Wad3Header {
    char magic[4];
    unsigned long entry_count;
    unsigned long directory_offset;
} Wad3Header;

/* One directory entry: where an entry's bytes are, its type and its
   name. `offset` counts from the start of the file. `padding` is kept
   as the file holds it. */
typedef struct Wad3DirectoryEntry {
    unsigned long offset;
    unsigned long stored_length;
    unsigned long length;
    unsigned char type;
    unsigned char compression;
    unsigned char padding[2];
    char name[16];
} Wad3DirectoryEntry;

/* The entry types the reader reads by their layout. */
enum {
    WAD3_TYPE_SPRAY_LOGO = 0x40,
    WAD3_TYPE_PICTURE = 0x42,
    WAD3_TYPE_TEXTURE = 0x43,
    WAD3_TYPE_FONT = 0x46
};

/* The colours that end a texture, a picture or a font. `colour_count`
   is as the file holds it, usually 256; 256 colours follow it whatever
   it says. Each colour is three bytes: red, green, blue. `padding` is
   the rest of the entry after the colours, `padding_length` bytes, and
   NULL when there are none. */
typedef struct Wad3Colours {
    unsigned int colour_count;
    unsigned char colours[256 * 3];
    unsigned char *padding;
    unsigned long padding_length;
} Wad3Colours;

/* A texture, or a spray logo, which has the same layout. The offsets
   count from the start of the entry. `pixels_1` is the full-size
   picture, `width` by `height` bytes; `pixels_2`, `pixels_4` and
   `pixels_8` are the half, quarter and eighth sizes, each a width and
   height divided by 2, 4 and 8, rounded down. Each picture is one byte
   a pixel, in rows from the top, each row from the left; a picture with
   no pixels is NULL. `name` is the texture's own name, which is the
   directory entry's name cut to 15 bytes and a zero when that name
   fills all 16. The two may differ in case. */
typedef struct Wad3Texture {
    char name[16];
    unsigned long width;
    unsigned long height;
    unsigned long offset_1;
    unsigned long offset_2;
    unsigned long offset_4;
    unsigned long offset_8;
    unsigned char *pixels_1;
    unsigned char *pixels_2;
    unsigned char *pixels_4;
    unsigned char *pixels_8;
    Wad3Colours colours;
} Wad3Texture;

/* A picture: `width` by `height` pixels, one byte each, in rows from the
   top, each row from the left. `pixels` is NULL when there are none. */
typedef struct Wad3Picture {
    unsigned long width;
    unsigned long height;
    unsigned char *pixels;
    Wad3Colours colours;
} Wad3Picture;

/* One character of a font. `offset` is where its top-left pixel is in
   the font's pixels: row times 256, plus column. Its height is the font's
   `row_height`. */
typedef struct Wad3Character {
    unsigned int offset;
    unsigned int width;
} Wad3Character;

/* A font: 256 characters, one for each byte value, and a picture that
   holds them. The picture is always 256 pixels wide, whatever `width`
   says, and `height` rows high: `pixels` is 256 by `height` bytes, and
   NULL when there are none. */
typedef struct Wad3Font {
    unsigned long width;
    unsigned long height;
    unsigned long row_count;
    unsigned long row_height;
    Wad3Character characters[256];
    unsigned char *pixels;
    Wad3Colours colours;
} Wad3Font;

/* One entry, as its directory entry describes it. Exactly one of the
   pointers is set, by the entry's type: `texture` for a texture or a
   spray logo, `picture`, `font`, or, for any other type, `bytes`, the
   entry's `directory_entry.stored_length` bytes as the file holds them
   (NULL when there are none). */
typedef struct Wad3Entry {
    Wad3DirectoryEntry directory_entry;
    Wad3Texture *texture;
    Wad3Picture *picture;
    Wad3Font *font;
    unsigned char *bytes;
} Wad3Entry;

/* A whole file: its header, and its entries in directory order, as
   many as `header.entry_count`. `entries` is NULL when there are none. */
typedef struct Wad3File {
    Wad3Header header;
    Wad3Entry *entries;
} Wad3File;

/* Why a file was refused: a sentence, and the offset from the start of
   the file where the reader found the fault. */
typedef struct Wad3Problem {
    const char *fault;
    unsigned long offset;
} Wad3Problem;

/* Reads the `length` bytes at `bytes` as a WAD3 file. Returns the file,
   or NULL when the file is refused or memory runs out; then, when
   `problem` is not NULL, fills it in, and "out of memory" is the fault
   when memory ran out. The result keeps no pointer to `bytes`. */
Wad3File *wad3_read(
    const unsigned char *bytes, unsigned long length, Wad3Problem *problem);

/* Frees a file that `wad3_read` returned, and everything in it. Does
   nothing when `file` is NULL. */
void wad3_free(Wad3File *file);

#endif /* WAD3_READER_H */

#ifdef WAD3_READER_IMPLEMENTATION

#include <stdlib.h>
#include <string.h>

/* Where the reader is, and the first fault it found. While an entry is
   read, `bytes` and `length` are the entry's own bytes, and `base` is
   where they start in the file, so that offsets in faults still count
   from the start of the file. */
typedef struct Wad3Reader {
    const unsigned char *bytes;
    unsigned long length;
    unsigned long offset;
    unsigned long base;
    const char *fault;
    unsigned long fault_offset;
} Wad3Reader;

/* Records why the file is refused, keeping the first fault only.
   Always returns 0, so that a caller can write `return
   wad3_reader_fail(...)`. */
static int wad3_reader_fail(Wad3Reader *reader, const char *fault)
{
    if (reader->fault == NULL) {
        reader->fault = fault;
        reader->fault_offset = reader->base + reader->offset;
    }
    return 0;
}

/* How many bytes are left after the reader's offset. */
static unsigned long wad3_reader_left(const Wad3Reader *reader)
{
    return reader->length - reader->offset;
}

/* Checks that `count` more bytes are there, and returns a pointer to
   them, moving the offset past them. Returns NULL, after recording the
   fault, when they run past the end. */
static const unsigned char *wad3_reader_take(
    Wad3Reader *reader, unsigned long count)
{

    const unsigned char *at;

    if (count > wad3_reader_left(reader)) {
        wad3_reader_fail(reader, "a field runs past the end of its part");
        return NULL;
    }
    at = reader->bytes + reader->offset;
    reader->offset += count;
    return at;
}

/* Moves to `offset`, refusing one past the end. */
static int wad3_reader_seek(Wad3Reader *reader, unsigned long offset)
{
    if (offset > reader->length) {
        return wad3_reader_fail(
            reader, "an offset is past the end of its part");
    }
    reader->offset = offset;
    return 1;
}

/* Reads `count` bytes as they are into `bytes`. */
static int wad3_reader_raw(
    Wad3Reader *reader, unsigned char *bytes, unsigned long count)
{

    const unsigned char *at = wad3_reader_take(reader, count);

    if (at == NULL) {
        return 0;
    }
    memcpy(bytes, at, count);
    return 1;
}

/* Reads a little-endian uint16. */
static int wad3_reader_uint16(Wad3Reader *reader, unsigned int *value)
{

    const unsigned char *at = wad3_reader_take(reader, 2);

    if (at == NULL) {
        return 0;
    }
    *value = (unsigned int)at[0] | (unsigned int)at[1] << 8;
    return 1;
}

/* Reads a little-endian uint32. */
static int wad3_reader_uint32(Wad3Reader *reader, unsigned long *value)
{

    const unsigned char *at = wad3_reader_take(reader, 4);

    if (at == NULL) {
        return 0;
    }
    *value = (unsigned long)at[0] | (unsigned long)at[1] << 8
        | (unsigned long)at[2] << 16 | (unsigned long)at[3] << 24;
    return 1;
}

/* Copies `count` bytes into `*copy`, newly allocated, or NULL when
   `count` is 0. */
static int wad3_reader_copy(
    Wad3Reader *reader, unsigned char **copy, unsigned long count)
{

    const unsigned char *at = wad3_reader_take(reader, count);

    if (at == NULL) {
        return 0;
    }
    if (count == 0) {
        return 1;
    }
    *copy = (unsigned char *)malloc(count);
    if (*copy == NULL) {
        return wad3_reader_fail(reader, "out of memory");
    }
    memcpy(*copy, at, count);
    return 1;
}

/* Reads a picture of `width` by `height` pixels into `*pixels`, refusing
   one whose size runs past the end without multiplying first, so that
   the size cannot overflow. */
static int wad3_reader_pixels(
    Wad3Reader *reader,
    unsigned char **pixels,
    unsigned long width,
    unsigned long height)
{
    if (width != 0 && height > wad3_reader_left(reader) / width) {
        return wad3_reader_fail(
            reader, "a picture runs past the end of its entry");
    }
    return wad3_reader_copy(reader, pixels, width * height);
}

/* Reads the colours, and keeps the rest of the entry as padding. */
static int wad3_reader_colours(Wad3Reader *reader, Wad3Colours *colours)
{
    if (!wad3_reader_uint16(reader, &colours->colour_count)
        || !wad3_reader_raw(
            reader, colours->colours, sizeof colours->colours)) {
        return 0;
    }
    colours->padding_length = wad3_reader_left(reader);
    return wad3_reader_copy(reader, &colours->padding, colours->padding_length);
}

/* Reads a texture or a spray logo: its fields, the four pictures where
   its offsets place them, then the colours straight after the eighth-
   size picture. */
static int wad3_reader_texture(Wad3Reader *reader, Wad3Texture *texture)
{
    if (!wad3_reader_raw(reader, (unsigned char *)texture->name, 16)
        || !wad3_reader_uint32(reader, &texture->width)
        || !wad3_reader_uint32(reader, &texture->height)
        || !wad3_reader_uint32(reader, &texture->offset_1)
        || !wad3_reader_uint32(reader, &texture->offset_2)
        || !wad3_reader_uint32(reader, &texture->offset_4)
        || !wad3_reader_uint32(reader, &texture->offset_8)) {
        return 0;
    }
    return wad3_reader_seek(reader, texture->offset_1)
        && wad3_reader_pixels(
            reader, &texture->pixels_1, texture->width, texture->height)
        && wad3_reader_seek(reader, texture->offset_2)
        && wad3_reader_pixels(
            reader, &texture->pixels_2, texture->width / 2, texture->height / 2)
        && wad3_reader_seek(reader, texture->offset_4)
        && wad3_reader_pixels(
            reader, &texture->pixels_4, texture->width / 4, texture->height / 4)
        && wad3_reader_seek(reader, texture->offset_8)
        && wad3_reader_pixels(
            reader, &texture->pixels_8, texture->width / 8, texture->height / 8)
        && wad3_reader_colours(reader, &texture->colours);
}

/* Reads a picture: its size, its pixels, then the colours. */
static int wad3_reader_picture(Wad3Reader *reader, Wad3Picture *picture)
{
    return wad3_reader_uint32(reader, &picture->width)
        && wad3_reader_uint32(reader, &picture->height)
        && wad3_reader_pixels(
            reader, &picture->pixels, picture->width, picture->height)
        && wad3_reader_colours(reader, &picture->colours);
}

/* Reads a font: its fields, its 256 characters, its picture, 256
   pixels wide, then the colours. */
static int wad3_reader_font(Wad3Reader *reader, Wad3Font *font)
{

    int i;

    if (!wad3_reader_uint32(reader, &font->width)
        || !wad3_reader_uint32(reader, &font->height)
        || !wad3_reader_uint32(reader, &font->row_count)
        || !wad3_reader_uint32(reader, &font->row_height)) {
        return 0;
    }
    for (i = 0; i < 256; i++) {
        if (!wad3_reader_uint16(reader, &font->characters[i].offset)
            || !wad3_reader_uint16(reader, &font->characters[i].width)) {
            return 0;
        }
    }
    return wad3_reader_pixels(reader, &font->pixels, 256, font->height)
        && wad3_reader_colours(reader, &font->colours);
}

/* Allocates one item of `size` bytes, set to zero, so that `wad3_free`
   can free an entry read only in part. */
static void *wad3_reader_allocate(Wad3Reader *reader, size_t size)
{

    void *item = calloc(1, size);

    if (item == NULL) {
        wad3_reader_fail(reader, "out of memory");
    }
    return item;
}

/* Reads one directory entry, then the entry it places, by its type,
   inside the entry's own bytes. */
static int wad3_reader_entry(
    Wad3Reader *reader,
    const unsigned char *file_bytes,
    unsigned long file_length,
    Wad3Entry *entry)
{

    Wad3DirectoryEntry *directory = &entry->directory_entry;
    Wad3Reader inside;
    int read;

    if (!wad3_reader_uint32(reader, &directory->offset)
        || !wad3_reader_uint32(reader, &directory->stored_length)
        || !wad3_reader_uint32(reader, &directory->length)
        || !wad3_reader_raw(reader, &directory->type, 1)
        || !wad3_reader_raw(reader, &directory->compression, 1)
        || !wad3_reader_raw(reader, directory->padding, 2)
        || !wad3_reader_raw(reader, (unsigned char *)directory->name, 16)) {
        return 0;
    }
    if (directory->compression != 0) {
        return wad3_reader_fail(reader, "an entry is compressed");
    }
    if (directory->length != directory->stored_length) {
        return wad3_reader_fail(reader, "an entry's two lengths differ");
    }
    if (directory->offset > file_length
        || directory->stored_length > file_length - directory->offset) {
        return wad3_reader_fail(
            reader, "an entry runs past the end of the file");
    }
    inside.bytes = file_bytes + directory->offset;
    inside.length = directory->stored_length;
    inside.offset = 0;
    inside.base = directory->offset;
    inside.fault = NULL;
    inside.fault_offset = 0;
    switch (directory->type) {
    case WAD3_TYPE_SPRAY_LOGO:
    case WAD3_TYPE_TEXTURE:
        entry->texture = (Wad3Texture *)wad3_reader_allocate(
            &inside, sizeof *entry->texture);
        read = entry->texture != NULL
            && wad3_reader_texture(&inside, entry->texture);
        break;
    case WAD3_TYPE_PICTURE:
        entry->picture = (Wad3Picture *)wad3_reader_allocate(
            &inside, sizeof *entry->picture);
        read = entry->picture != NULL
            && wad3_reader_picture(&inside, entry->picture);
        break;
    case WAD3_TYPE_FONT:
        entry->font = (Wad3Font *)wad3_reader_allocate(
            &inside, sizeof *entry->font);
        read = entry->font != NULL && wad3_reader_font(&inside, entry->font);
        break;
    default:
        read = wad3_reader_copy(&inside, &entry->bytes, inside.length);
        break;
    }
    if (!read) {
        reader->fault = inside.fault;
        reader->fault_offset = inside.fault_offset;
    }
    return read;
}

/* Reads the header, then the directory and every entry. */
static int wad3_reader_file(Wad3Reader *reader, Wad3File *file)
{

    Wad3Header *header = &file->header;
    unsigned long i;

    if (!wad3_reader_raw(reader, (unsigned char *)header->magic, 4)) {
        return 0;
    }
    if (memcmp(header->magic, "WAD3", 4) != 0) {
        reader->offset = 0;
        return wad3_reader_fail(reader, "the magic is not WAD3");
    }
    if (!wad3_reader_uint32(reader, &header->entry_count)
        || !wad3_reader_uint32(reader, &header->directory_offset)
        || !wad3_reader_seek(reader, header->directory_offset)) {
        return 0;
    }
    if (header->entry_count > wad3_reader_left(reader) / 32) {
        return wad3_reader_fail(
            reader, "the directory runs past the end of the file");
    }
    if (header->entry_count == 0) {
        return 1;
    }
    file->entries = (Wad3Entry *)calloc(
        (size_t)header->entry_count, sizeof *file->entries);
    if (file->entries == NULL) {
        return wad3_reader_fail(reader, "out of memory");
    }
    for (i = 0; i < header->entry_count; i++) {
        if (!wad3_reader_entry(
            reader, reader->bytes, reader->length, &file->entries[i])) {
            return 0;
        }
    }
    return 1;
}

Wad3File *wad3_read(
    const unsigned char *bytes, unsigned long length, Wad3Problem *problem)
{

    Wad3Reader reader;
    Wad3File *file;

    reader.bytes = bytes;
    reader.length = length;
    reader.offset = 0;
    reader.base = 0;
    reader.fault = NULL;
    reader.fault_offset = 0;
    file = (Wad3File *)calloc(1, sizeof *file);
    if (file == NULL) {
        wad3_reader_fail(&reader, "out of memory");
    } else if (!wad3_reader_file(&reader, file)) {
        wad3_free(file);
        file = NULL;
    }
    if (file == NULL && problem != NULL) {
        problem->fault = reader.fault;
        problem->offset = reader.fault_offset;
    }
    return file;
}

/* Frees a texture, its pictures and its padding. */
static void wad3_reader_free_texture(Wad3Texture *texture)
{
    free(texture->pixels_1);
    free(texture->pixels_2);
    free(texture->pixels_4);
    free(texture->pixels_8);
    free(texture->colours.padding);
    free(texture);
}

void wad3_free(Wad3File *file)
{

    unsigned long i;
    Wad3Entry *entry;

    if (file == NULL) {
        return;
    }
    if (file->entries != NULL) {
        for (i = 0; i < file->header.entry_count; i++) {
            entry = &file->entries[i];
            if (entry->texture != NULL) {
                wad3_reader_free_texture(entry->texture);
            }
            if (entry->picture != NULL) {
                free(entry->picture->pixels);
                free(entry->picture->colours.padding);
                free(entry->picture);
            }
            if (entry->font != NULL) {
                free(entry->font->pixels);
                free(entry->font->colours.padding);
                free(entry->font);
            }
            free(entry->bytes);
        }
        free(file->entries);
    }
    free(file);
}

#endif /* WAD3_READER_IMPLEMENTATION */
