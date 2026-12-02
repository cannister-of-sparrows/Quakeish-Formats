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


/* pak_reader.h: a reference reader for `.pak` archives, magic `PACK`,
   which Quake, Hexen II, Quake 2 and the games and tools built on them
   write.

   This header reads a whole archive, already in memory, into plain
   structs: the header and the directory, with each entry's name and the
   place and length of its item. It reads only; it has no writer. Every
   number in the file is little-endian, with no padding between fields.
   The structs hold the fields in the order the file holds them.

   To use it, write

       #define PAK_READER_IMPLEMENTATION
       #include "pak_reader.h"

   in exactly one C file. Every other file includes the header without
   the define, and gets only the declarations. Then call `pak_read` with
   the archive's bytes, look at the `PakFile` it returns, and give it to
   `pak_free` when done. `pak_find` finds an entry by name.

   Archives run to gigabytes, so the reader does not copy the items. An
   entry's item is the `length` bytes at `place` in the bytes given to
   `pak_read`; the reader checks that every item lies inside them. It
   keeps no pointer to those bytes, so the caller keeps them for as long
   as it reads items.

   An entry's name is 56 bytes: a path, a zero, and then zeros or
   whatever the writing tool's memory held. The reader keeps every name
   as its 56 bytes.

   The reader checks every count and length against the bytes there
   before it reads or allocates anything, and never reads past the end
   of the buffer. It refuses an archive whose structure is damaged: a
   magic other than `PACK`, a negative place or length, and a directory
   or item that runs past the end of the archive. It reads
   `directory_length` / 64 entries, rounded down, as the games do. It
   keeps the values of fields as they are, and does not refuse what the
   games accept, such as entries out of order, two entries with the same
   name, empty items, items that overlap, or bytes no entry covers.

   It assumes 8-bit bytes. Numbers are decoded from the file byte by
   byte, so the host's byte order does not matter. Memory comes from
   `malloc` and goes back through `free`. The reader holds no state
   between calls, so separate calls may run on separate threads. */

#ifndef PAK_READER_H
#define PAK_READER_H

/* The header, as the file holds it. `magic` is `PACK`, with no zero. */
typedef struct PakHeader {
    char magic[4];
    long directory_place;
    long directory_length;
} PakHeader;

/* One entry of the directory: the item's path, and where its bytes lie
   in the archive. */
typedef struct PakEntry {
    char name[56];
    long place;
    long length;
} PakEntry;

/* A whole archive: its header and `entry_count` entries, in the
   directory's order. `entries` is NULL when there are none. */
typedef struct PakFile {
    PakHeader header;
    long entry_count;
    PakEntry *entries;
} PakFile;

/* Why an archive was refused: a sentence, and the offset from the start
   of the archive where the reader found the fault. */
typedef struct PakProblem {
    const char *fault;
    unsigned long offset;
} PakProblem;

/* Reads the `length` bytes at `bytes` as an archive. Returns the
   archive, or NULL when it is refused or memory runs out; then, when
   `problem` is not NULL, fills it in, and "out of memory" is the fault
   when memory ran out. The result keeps no pointer to `bytes`. */
PakFile *pak_read(
    const unsigned char *bytes, unsigned long length, PakProblem *problem);

/* Frees an archive that `pak_read` returned, and everything in it.
   Does nothing when `file` is NULL. */
void pak_free(PakFile *file);

/* Gives the number of the first entry whose name is `name` exactly, in
   the same case, as Quake finds it, or -1 when there is none. A name
   ends at its first zero, or after 56 bytes. */
long pak_find(const PakFile *file, const char *name);

#endif /* PAK_READER_H */

#ifdef PAK_READER_IMPLEMENTATION

#include <stdlib.h>
#include <string.h>

/* Where the reader is, and the first fault it found. */
typedef struct PakReader {
    const unsigned char *bytes;
    unsigned long length;
    unsigned long offset;
    const char *fault;
    unsigned long fault_offset;
} PakReader;

/* Records why the archive is refused, keeping the first fault only.
   Always returns 0, so that a caller can write `return
   pak_reader_fail(...)`. */
static int pak_reader_fail(PakReader *reader, const char *fault)
{
    if (reader->fault == NULL) {
        reader->fault = fault;
        reader->fault_offset = reader->offset;
    }
    return 0;
}

/* Decodes the little-endian int32 at `at`. */
static long pak_reader_int32_at(const unsigned char *at)
{

    unsigned long bits = (unsigned long)at[0] | (unsigned long)at[1] << 8
        | (unsigned long)at[2] << 16 | (unsigned long)at[3] << 24;

    return bits >= 0x80000000UL
        ? -(long)(0xFFFFFFFFUL - bits) - 1
        : (long)bits;
}

/* Says whether `length` bytes from `place` lie inside the archive. Both
   are at least 0. */
static int pak_reader_inside(const PakReader *reader, long place, long length)
{
    return (unsigned long)place <= reader->length
        && (unsigned long)length <= reader->length - (unsigned long)place;
}

/* Reads the header, refusing a magic other than `PACK`, a negative
   directory place or length, and a directory that runs past the end. */
static int pak_reader_header(PakReader *reader, PakHeader *header)
{
    if (reader->length < 12) {
        reader->offset = reader->length;
        return pak_reader_fail(reader, "the header runs past the end");
    }
    memcpy(header->magic, reader->bytes, 4);
    if (memcmp(header->magic, "PACK", 4) != 0) {
        return pak_reader_fail(reader, "the magic is not PACK");
    }
    header->directory_place = pak_reader_int32_at(reader->bytes + 4);
    header->directory_length = pak_reader_int32_at(reader->bytes + 8);
    reader->offset = 4;
    if (header->directory_place < 0 || header->directory_length < 0) {
        return pak_reader_fail(
            reader, "the directory's place or length is negative");
    }
    if (!pak_reader_inside(
            reader, header->directory_place, header->directory_length)) {
        return pak_reader_fail(
            reader, "the directory runs past the end of the archive");
    }
    return 1;
}

/* Reads the entries, refusing one whose place or length is negative or
   whose item runs past the end. */
static int pak_reader_entries(PakReader *reader, PakFile *file)
{

    long count = file->header.directory_length / 64;
    long i;

    file->entry_count = count;
    if (count == 0) {
        return 1;
    }
    file->entries = (PakEntry *)calloc((size_t)count, sizeof *file->entries);
    if (file->entries == NULL) {
        return pak_reader_fail(reader, "out of memory");
    }
    for (i = 0; i < count; i++) {
        PakEntry *entry = &file->entries[i];
        const unsigned char *at = reader->bytes
            + file->header.directory_place + i * 64;
        reader->offset = (unsigned long)file->header.directory_place
            + (unsigned long)i * 64;
        memcpy(entry->name, at, 56);
        entry->place = pak_reader_int32_at(at + 56);
        entry->length = pak_reader_int32_at(at + 60);
        if (entry->place < 0 || entry->length < 0) {
            reader->offset += 56;
            return pak_reader_fail(
                reader, "an entry's place or length is negative");
        }
        if (!pak_reader_inside(reader, entry->place, entry->length)) {
            reader->offset += 56;
            return pak_reader_fail(
                reader, "an item runs past the end of the archive");
        }
    }
    return 1;
}

PakFile *pak_read(
    const unsigned char *bytes, unsigned long length, PakProblem *problem)
{

    PakReader reader;
    PakFile *file;

    reader.bytes = bytes;
    reader.length = length;
    reader.offset = 0;
    reader.fault = NULL;
    reader.fault_offset = 0;
    file = (PakFile *)calloc(1, sizeof *file);
    if (file == NULL) {
        pak_reader_fail(&reader, "out of memory");
    } else if (!pak_reader_header(&reader, &file->header)
        || !pak_reader_entries(&reader, file)) {
        pak_free(file);
        file = NULL;
    }
    if (file == NULL && problem != NULL) {
        problem->fault = reader.fault;
        problem->offset = reader.fault_offset;
    }
    return file;
}

void pak_free(PakFile *file)
{
    if (file == NULL) {
        return;
    }
    free(file->entries);
    free(file);
}

long pak_find(const PakFile *file, const char *name)
{

    size_t length = strlen(name);
    long i;

    if (length > 56) {
        return -1;
    }
    for (i = 0; i < file->entry_count; i++) {
        const char *entry = file->entries[i].name;
        if (memcmp(entry, name, length) == 0
            && (length == 56 || entry[length] == '\0')) {
            return i;
        }
    }
    return -1;
}

#endif /* PAK_READER_IMPLEMENTATION */
