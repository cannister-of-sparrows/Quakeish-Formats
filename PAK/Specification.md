# The PAK format

Quake, Hexen II, Quake 2 and the games and tools built on them keep
many files in one `.pak` archive: a header, the files' bytes, and a
directory naming each file and where its bytes lie. This is a
byte-level reference to the format, which has no versions.

## Conventions

- Every number is little-endian.
- Structures have no padding inside them.
- A place is an offset in bytes from the start of the archive. A length
  is a count of bytes.
- A count is a signed 32-bit number.

| Type | Size | Meaning |
|---|---|---|
| int32 | 4 | A signed 32-bit number. |
| char[n] | n | n bytes holding a name (see "Names"). |

### Confidence

- **Confirmed:** verified.
- **Inferred:** fits everything known, but not verified.
- **Unconfirmed:** reported, but not verified.
- **Unknown:** the field's size and place are known, its meaning is
  not.

A fact with no mark is confirmed.

### Names

An entry's name is a char[56]: a path, a zero, and then zeros or
whatever the writing tool's memory held. The path's folders are parted
by `/`, such as `maps/e1m1.bsp`, with no `/` at the start; a few names
hold a `\` instead. Names are printable ASCII, usually lower case.

## Structure

```
archive
├── header
├── items, each an entry's bytes, anywhere after the header
└── directory, anywhere after the header
    └── entries, directory_length / 64 of them
```

The header comes first; the items and the directory may lie anywhere
after it, in any order. Usually the items follow the header with no
gaps, in the directory's order, and the directory ends the archive.
Bytes that no entry and not the directory covers may lie between them,
such as an item an earlier directory named.

## Header

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | char[4] | `magic` | `PACK`, with no zero. |
| 4 | 4 | int32 | `directory_place` | Where the directory starts. |
| 8 | 4 | int32 | `directory_length` | The directory's length in bytes: 64 times the number of entries. |

The header is 12 bytes.

## Directory

`directory_length` / 64 entries, rounded down, one after another. An
entry:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 56 | char[56] | `name` | The item's path (see "Names"). |
| 56 | 4 | int32 | `place` | Where the item's bytes start. |
| 60 | 4 | int32 | `length` | How many bytes the item has; 0 for an empty item. |

The entries may be in any order. Two entries may have the same name;
the games read the first. Items do not overlap each other or the
directory (inferred).

## Items

| Size | Type | Field | Meaning |
|---|---|---|---|
| `length` | byte[] | `bytes` | The bytes of the file the entry names, as they are, with nothing added. |

## Versions

The format has no version field. The games read it alike, apart from
how many entries they take and how they match names:

| Game | Entries at most | Name matching | Confidence |
|---|---|---|---|
| Quake | 2,048; the game stops with an error at more | Exact, in the same case | Confirmed |
| Quake 2 | 4,096; the game stops with an error at more | In any case | Confirmed |
| Hexen II | Unknown | Unknown | Unknown |
| Quake's and Quake 2's re-releases | More than 14,000 | Unknown | Inferred |
