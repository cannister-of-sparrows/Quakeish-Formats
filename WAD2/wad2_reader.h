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


/* wad2_reader.h: a reference reader for Quake's WAD2 archives, magic
   `WAD2`, which Quake and Hexen II read.

   This header reads a whole WAD2 `.wad` file, already in memory, into
   plain structs: the header, the directory, and every entry's bytes.
   Where an entry's type and bytes fit the layout, it also gives the
   entry's fields: a texture's name, sides and four pictures, a
   picture's sides and pixels, or a palette's 256 colours. It reads
   only; it has no writer. Every number in the file is little-endian,
   with no padding between fields. The structs hold the fields in the
   order the file holds them.

   To use it, write

       #define WAD2_READER_IMPLEMENTATION
       #include "wad2_reader.h"

   in exactly one C file. Every other file includes the header without
   the define, and gets only the declarations. Then call `wad2_read`
   with the file's bytes, look at the `Wad2File` it returns, and give it
   to `wad2_free` when done. `wad2_find` finds an entry by name, as the
   game does.

   The game reads some entries by their name, not their type: Quake's
   console font `CONCHARS` has the type of a texture, but is a bare
   picture of 128 by 128 pixels with no texture fields. So the reader
   keeps every entry's bytes, and gives a texture's or a picture's
   fields only when they fit inside the entry; otherwise they are NULL,
   and the bytes are all there is. It does not read the fields of an
   entry whose `compression` is not 0.

   A name is 16 bytes: the name, a zero, and then zeros or whatever the
   writing tool's memory held. A name may fill all 16 bytes with no
   zero, so it is not always a C string. The reader keeps every name as
   its 16 bytes.

   The reader checks every offset, count and length against the bytes
   there before it reads or allocates anything, and never reads past
   the end of the buffer or of an entry. It refuses a file whose
   structure is damaged: a magic other than `WAD2`, a negative count,
   offset or length, and a directory or an entry that runs past the end
   of the file. It keeps the values of fields as they are, and does not
   refuse what the game accepts, such as an entry type it does not
   know, two lengths that differ, entries out of order, two entries
   with the same name, or bytes no entry covers.

   It assumes 8-bit bytes. Numbers are decoded from the file byte by
   byte, so the host's byte order does not matter. Memory comes from
   `malloc` and goes back through `free`. The reader holds no state
   between calls, so separate calls may run on separate threads. */

#ifndef WAD2_READER_H
#define WAD2_READER_H

/* The first 12 bytes of the file. `magic` is `WAD2`, with no zero. */
typedef struct Wad2Header {
    char magic[4];
    long entry_count;
    long directory_offset;
} Wad2Header;

/* One directory entry: where an entry's bytes are, its type and its
   name. `offset` counts from the start of the file. `padding` is kept
   as the file holds it. */
typedef struct Wad2DirectoryEntry {
    long offset;
    long stored_length;
    long length;
    unsigned char type;
    unsigned char compression;
    unsigned char padding[2];
    char name[16];
} Wad2DirectoryEntry;

/* The entry types the reader reads by their layout. */
enum {
    WAD2_TYPE_PALETTE = 0x40,
    WAD2_TYPE_PICTURE = 0x42,
    WAD2_TYPE_TEXTURE = 0x44
};

/* A texture. The offsets count from the start of the entry. `pixels_1`
   is the full-size picture, `width` by `height` bytes; `pixels_2`,
   `pixels_4` and `pixels_8` are the half, quarter and eighth sizes,
   each a width and height divided by 2, 4 and 8, rounded down. Each
   picture is one byte a pixel, in rows from the top, each row from the
   left, and points into the entry's `bytes`; a picture with no pixels
   is NULL. */
typedef struct Wad2Texture {
    char name[16];
    unsigned long width;
    unsigned long height;
    unsigned long offset_1;
    unsigned long offset_2;
    unsigned long offset_4;
    unsigned long offset_8;
    const unsigned char *pixels_1;
    const unsigned char *pixels_2;
    const unsigned char *pixels_4;
    const unsigned char *pixels_8;
} Wad2Texture;

/* A picture: `width` by `height` pixels, one byte each, in rows from the
   top, each row from the left. `pixels` points into the entry's
   `bytes`, and is NULL when there are none. */
typedef struct Wad2Picture {
    long width;
    long height;
    const unsigned char *pixels;
} Wad2Picture;

/* One entry, as its directory entry describes it. `bytes` is the
   entry's `directory_entry.stored_length` bytes as the file holds them,
   NULL when there are none. `texture`, `picture` and `colours` are set
   only for an uncompressed entry of their type whose fields fit inside
   its bytes, and are NULL otherwise: `texture` for type 0x44,
   `picture` for type 0x42, and `colours`, 256 colours of red, green and
   blue that point into `bytes`, for type 0x40. */
typedef struct Wad2Entry {
    Wad2DirectoryEntry directory_entry;
    unsigned char *bytes;
    Wad2Texture *texture;
    Wad2Picture *picture;
    const unsigned char *colours;
} Wad2Entry;

/* A whole file: its header, and its entries in directory order, as
   many as `header.entry_count`. `entries` is NULL when there are none. */
typedef struct Wad2File {
    Wad2Header header;
    Wad2Entry *entries;
} Wad2File;

/* Why a file was refused: a sentence, and the offset from the start of
   the file where the reader found the fault. */
typedef struct Wad2Problem {
    const char *fault;
    unsigned long offset;
} Wad2Problem;

/* Reads the `length` bytes at `bytes` as a WAD2 file. Returns the file,
   or NULL when the file is refused or memory runs out; then, when
   `problem` is not NULL, fills it in, and "out of memory" is the fault
   when memory ran out. The result keeps no pointer to `bytes`. */
Wad2File *wad2_read(
    const unsigned char *bytes, unsigned long length, Wad2Problem *problem);

/* Frees a file that `wad2_read` returned, and everything in it. Does
   nothing when `file` is NULL. */
void wad2_free(Wad2File *file);

/* Gives the number of the first entry whose name is `name` in any case,
   as the game finds it, or -1 when there is none. A name ends at its
   first zero, or after 16 bytes. */
long wad2_find(const Wad2File *file, const char *name);

#endif /* WAD2_READER_H */

#ifdef WAD2_READER_IMPLEMENTATION

#include <stdlib.h>
#include <string.h>

/* Where the reader is, and the first fault it found. */
typedef struct Wad2Reader {
    const unsigned char *bytes;
    unsigned long length;
    unsigned long offset;
    const char *fault;
    unsigned long fault_offset;
} Wad2Reader;

/* Records why the file is refused, keeping the first fault only.
   Always returns 0, so that a caller can write `return
   wad2_reader_fail(...)`. */
static int wad2_reader_fail(Wad2Reader *reader, const char *fault)
{
    if (reader->fault == NULL) {
        reader->fault = fault;
        reader->fault_offset = reader->offset;
    }
    return 0;
}

/* Decodes the little-endian uint32 at `at`. */
static unsigned long wad2_reader_uint32_at(const unsigned char *at)
{
    return (unsigned long)at[0] | (unsigned long)at[1] << 8
        | (unsigned long)at[2] << 16 | (unsigned long)at[3] << 24;
}

/* Decodes the little-endian int32 at `at`. */
static long wad2_reader_int32_at(const unsigned char *at)
{

    unsigned long bits = wad2_reader_uint32_at(at);

    return bits >= 0x80000000UL
        ? -(long)(0xFFFFFFFFUL - bits) - 1
        : (long)bits;
}

/* Says whether `count` bytes from `offset` lie inside the first `length`
   bytes. */
static int wad2_reader_inside(
    unsigned long offset, unsigned long count, unsigned long length)
{
    return offset <= length && count <= length - offset;
}

/* Gives a picture of `width` by `height` bytes at `offset` in the
   `length` bytes at `bytes`, or sets `*fits` to 0 when it runs past
   their end. Returns NULL for a picture with no pixels. Checks before it
   multiplies, so that the size cannot overflow. */
static const unsigned char *wad2_reader_pixels(
    const unsigned char *bytes,
    unsigned long length,
    unsigned long offset,
    unsigned long width,
    unsigned long height,
    int *fits)
{
    if (offset > length
        || (height != 0 && width > (length - offset) / height)) {
        *fits = 0;
        return NULL;
    }
    return width * height == 0 ? NULL : bytes + offset;
}

/* Reads the texture fields of `entry`, when they fit inside its bytes. */
static int wad2_reader_texture(Wad2Reader *reader, Wad2Entry *entry)
{

    const unsigned char *at = entry->bytes;
    unsigned long length = (unsigned long)entry->directory_entry.stored_length;
    Wad2Texture texture;
    int fits = 1;

    if (length < 40) {
        return 1;
    }
    memcpy(texture.name, at, 16);
    texture.width = wad2_reader_uint32_at(at + 16);
    texture.height = wad2_reader_uint32_at(at + 20);
    texture.offset_1 = wad2_reader_uint32_at(at + 24);
    texture.offset_2 = wad2_reader_uint32_at(at + 28);
    texture.offset_4 = wad2_reader_uint32_at(at + 32);
    texture.offset_8 = wad2_reader_uint32_at(at + 36);
    texture.pixels_1 = wad2_reader_pixels(
        at, length, texture.offset_1, texture.width, texture.height, &fits);
    texture.pixels_2 = wad2_reader_pixels(
        at,
        length,
        texture.offset_2,
        texture.width / 2,
        texture.height / 2,
        &fits);
    texture.pixels_4 = wad2_reader_pixels(
        at,
        length,
        texture.offset_4,
        texture.width / 4,
        texture.height / 4,
        &fits);
    texture.pixels_8 = wad2_reader_pixels(
        at,
        length,
        texture.offset_8,
        texture.width / 8,
        texture.height / 8,
        &fits);
    if (!fits) {
        return 1;
    }
    entry->texture = (Wad2Texture *)malloc(sizeof *entry->texture);
    if (entry->texture == NULL) {
        return wad2_reader_fail(reader, "out of memory");
    }
    *entry->texture = texture;
    return 1;
}

/* Reads the picture fields of `entry`, when they fit inside its bytes. */
static int wad2_reader_picture(Wad2Reader *reader, Wad2Entry *entry)
{

    const unsigned char *at = entry->bytes;
    unsigned long length = (unsigned long)entry->directory_entry.stored_length;
    Wad2Picture picture;
    int fits = 1;

    if (length < 8) {
        return 1;
    }
    picture.width = wad2_reader_int32_at(at);
    picture.height = wad2_reader_int32_at(at + 4);
    if (picture.width < 0 || picture.height < 0) {
        return 1;
    }
    picture.pixels = wad2_reader_pixels(
        at,
        length,
        8,
        (unsigned long)picture.width,
        (unsigned long)picture.height,
        &fits);
    if (!fits) {
        return 1;
    }
    entry->picture = (Wad2Picture *)malloc(sizeof *entry->picture);
    if (entry->picture == NULL) {
        return wad2_reader_fail(reader, "out of memory");
    }
    *entry->picture = picture;
    return 1;
}

/* Reads one directory entry, refusing a negative offset or length and
   an entry that runs past the end of the file, then copies the entry's
   bytes and reads the fields of its type. */
static int wad2_reader_entry(
    Wad2Reader *reader, const unsigned char *at, Wad2Entry *entry)
{

    Wad2DirectoryEntry *directory_entry = &entry->directory_entry;

    directory_entry->offset = wad2_reader_int32_at(at);
    directory_entry->stored_length = wad2_reader_int32_at(at + 4);
    directory_entry->length = wad2_reader_int32_at(at + 8);
    directory_entry->type = at[12];
    directory_entry->compression = at[13];
    memcpy(directory_entry->padding, at + 14, 2);
    memcpy(directory_entry->name, at + 16, 16);
    if (directory_entry->offset < 0 || directory_entry->stored_length < 0
        || directory_entry->length < 0) {
        return wad2_reader_fail(
            reader, "an entry's offset or length is negative");
    }
    if (!wad2_reader_inside(
            (unsigned long)directory_entry->offset,
            (unsigned long)directory_entry->stored_length,
            reader->length)) {
        return wad2_reader_fail(
            reader, "an entry runs past the end of the file");
    }
    if (directory_entry->stored_length == 0) {
        return 1;
    }
    entry->bytes = (unsigned char *)malloc(
        (size_t)directory_entry->stored_length);
    if (entry->bytes == NULL) {
        return wad2_reader_fail(reader, "out of memory");
    }
    memcpy(
        entry->bytes,
        reader->bytes + directory_entry->offset,
        (size_t)directory_entry->stored_length);
    if (directory_entry->compression != 0) {
        return 1;
    }
    if (directory_entry->type == WAD2_TYPE_TEXTURE) {
        return wad2_reader_texture(reader, entry);
    }
    if (directory_entry->type == WAD2_TYPE_PICTURE) {
        return wad2_reader_picture(reader, entry);
    }
    if (directory_entry->type == WAD2_TYPE_PALETTE
        && directory_entry->stored_length >= 768) {
        entry->colours = entry->bytes;
    }
    return 1;
}

/* Reads the header and the directory, refusing a magic other than
   `WAD2`, a negative count or offset, and a directory that runs past
   the end of the file. */
static int wad2_reader_file(Wad2Reader *reader, Wad2File *file)
{

    Wad2Header *header = &file->header;
    long i;

    if (reader->length < 12) {
        reader->offset = reader->length;
        return wad2_reader_fail(reader, "the header runs past the end");
    }
    memcpy(header->magic, reader->bytes, 4);
    if (memcmp(header->magic, "WAD2", 4) != 0) {
        return wad2_reader_fail(reader, "the magic is not WAD2");
    }
    header->entry_count = wad2_reader_int32_at(reader->bytes + 4);
    header->directory_offset = wad2_reader_int32_at(reader->bytes + 8);
    reader->offset = 4;
    if (header->entry_count < 0 || header->directory_offset < 0) {
        return wad2_reader_fail(
            reader, "the entry count or the directory's offset is negative");
    }
    if ((unsigned long)header->directory_offset > reader->length
        || (unsigned long)header->entry_count
            > (reader->length - (unsigned long)header->directory_offset)
                / 32) {
        return wad2_reader_fail(
            reader, "the directory runs past the end of the file");
    }
    if (header->entry_count == 0) {
        return 1;
    }
    file->entries = (Wad2Entry *)calloc(
        (size_t)header->entry_count, sizeof *file->entries);
    if (file->entries == NULL) {
        return wad2_reader_fail(reader, "out of memory");
    }
    for (i = 0; i < header->entry_count; i++) {
        reader->offset = (unsigned long)header->directory_offset
            + (unsigned long)i * 32;
        if (!wad2_reader_entry(
                reader, reader->bytes + reader->offset, &file->entries[i])) {
            return 0;
        }
    }
    return 1;
}

Wad2File *wad2_read(
    const unsigned char *bytes, unsigned long length, Wad2Problem *problem)
{

    Wad2Reader reader;
    Wad2File *file;

    reader.bytes = bytes;
    reader.length = length;
    reader.offset = 0;
    reader.fault = NULL;
    reader.fault_offset = 0;
    file = (Wad2File *)calloc(1, sizeof *file);
    if (file == NULL) {
        wad2_reader_fail(&reader, "out of memory");
    } else if (!wad2_reader_file(&reader, file)) {
        wad2_free(file);
        file = NULL;
    }
    if (file == NULL && problem != NULL) {
        problem->fault = reader.fault;
        problem->offset = reader.fault_offset;
    }
    return file;
}

void wad2_free(Wad2File *file)
{

    long i;

    if (file == NULL) {
        return;
    }
    if (file->entries != NULL) {
        for (i = 0; i < file->header.entry_count; i++) {
            free(file->entries[i].bytes);
            free(file->entries[i].texture);
            free(file->entries[i].picture);
        }
        free(file->entries);
    }
    free(file);
}

/* Gives `c` in lower case, for ASCII letters only, as the game does. */
static int wad2_reader_lower(int c)
{
    return c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c;
}

long wad2_find(const Wad2File *file, const char *name)
{

    long i;
    int k;

    for (i = 0; i < file->header.entry_count; i++) {
        const char *entry = file->entries[i].directory_entry.name;
        for (k = 0; k < 16; k++) {
            if (wad2_reader_lower((unsigned char)entry[k])
                != wad2_reader_lower((unsigned char)name[k])) {
                break;
            }
            if (name[k] == '\0') {
                return i;
            }
        }
        if (k == 16 && name[16] == '\0') {
            return i;
        }
    }
    return -1;
}

#endif /* WAD2_READER_IMPLEMENTATION */
