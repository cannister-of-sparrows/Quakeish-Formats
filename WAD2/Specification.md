# The WAD2 format

Quake and Hexen II keep textures, pictures and the palette in WAD2
archives, `.wad` files: the game's own `gfx.wad`, and the texture WADs
that map compilers read. This is a byte-level reference to the format.

## Conventions

- Every number is little-endian.
- Fields follow each other with no padding between them, except where
  a table names it.
- Offsets are in bytes. An entry's offsets count from the start of the
  file; offsets inside an entry count from the start of the entry.
- A pixel is one byte: a position in the game's 256 colours, its
  palette, which a texture or picture does not hold.

| Type | Size | Meaning |
|---|---|---|
| byte | 1 | An unsigned 8-bit number. |
| int32 | 4 | A signed 32-bit number. |
| uint32 | 4 | An unsigned 32-bit number. |
| char[n] | n | n bytes holding a name (see "Names"). |

### Confidence

- **Confirmed:** verified.
- **Inferred:** fits everything known, but not verified.
- **Unconfirmed:** reported, but not verified.
- **Unknown:** the field's size and place are known, its meaning is
  not.

A fact with no mark is confirmed.

### Names

A name is a char[16]: the name, a zero, and then zeros or whatever the
writing tool's memory held. The name's bytes are printable ASCII, in
upper or lower case. The game finds a name in any case, and the first
entry with the name wins.

## Structure

```
file
├── header
├── entries, anywhere after the header
│   ├── palette (0x40)
│   ├── picture (0x42)
│   └── texture (0x44)
└── directory, anywhere after the header
    └── directory entry
```

Usually the entries start at offset 12, straight after the header, and
follow each other with no gaps, and the directory follows the last
entry and ends the file. In some files the directory lies before the
last entries, or bytes that no entry covers lie between entries. The
directory's offsets are what place the entries.

## Header

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | char[4] | `magic` | `WAD2`, with no zero. The game stops with an error at any other magic. |
| 4 | 4 | int32 | `entry_count` | How many directory entries there are. |
| 8 | 4 | int32 | `directory_offset` | Where the directory starts. |

## Directory

`entry_count` directory entries of 32 bytes each, starting at
`directory_offset`. A directory entry:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | int32 | `offset` | Where the entry's bytes start. |
| 4 | 4 | int32 | `stored_length` | How many bytes the entry takes in the file. |
| 8 | 4 | int32 | `length` | How many bytes the entry holds once unpacked. Equal to `stored_length`. |
| 12 | 1 | byte | `type` | What the entry holds (see "Entry types"). |
| 13 | 1 | byte | `compression` | 0: the entry is stored as it is. 1 marks an entry packed with LZSS; none exists, and the game does not unpack it. |
| 14 | 2 | byte[2] | `padding` | Zeros, `0xFF`, or whatever the writing tool's memory held. |
| 16 | 16 | char[16] | `name` | The entry's name. |

## Palettes (type 0x40)

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 768 | byte[256 × 3] | `colours` | 256 colours, each three bytes: red, green, blue. |

## Pictures (type 0x42)

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | int32 | `width` | Width in pixels. |
| 4 | 4 | int32 | `height` | Height in pixels. |
| 8 | `width` × `height` | byte[] | `pixels` | The picture, in rows from the top, each row from the left. |

## Textures (type 0x44)

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 16 | char[16] | `name` | The texture's name: usually the directory entry's name, in any case. In some files it is empty, or another texture's name. |
| 16 | 4 | uint32 | `width` | Width in pixels; a multiple of 16. |
| 20 | 4 | uint32 | `height` | Height in pixels; a multiple of 16. |
| 24 | 4 | uint32 | `offset_1` | Where the full-size picture starts: 40. |
| 28 | 4 | uint32 | `offset_2` | Where the half-size picture starts: straight after the full-size one. |
| 32 | 4 | uint32 | `offset_4` | Where the quarter-size picture starts: straight after the half-size one. |
| 36 | 4 | uint32 | `offset_8` | Where the eighth-size picture starts: straight after the quarter-size one. |

Then the four pictures, each one byte a pixel, in rows from the top,
each row from the left:

| Picture | Width × height |
|---|---|
| Full size | `width` × `height` |
| Half size | `width` / 2 × `height` / 2 |
| Quarter size | `width` / 4 × `height` / 4 |
| Eighth size | `width` / 8 × `height` / 8 |

In some files a texture has more bytes after the eighth-size picture,
not zeros, to the end of the entry (unknown).

The game's console fonts are entries of type 0x44 that hold no texture
fields: Quake's `CONCHARS` is a bare picture of 128 × 128 pixels, and
Hexen II's `TINYFONT` a bare picture of 4,096 bytes.

## Values

### Entry types

| `type` | Meaning | Confidence |
|---|---|---|
| `0x01` | A label, holding nothing. | Unconfirmed |
| `0x40` | A palette. | Confirmed |
| `0x41` | Unknown. | Unknown |
| `0x42` | A picture. | Confirmed |
| `0x43` | A sound. | Unconfirmed |
| `0x44` | A texture, or a console font (see "Textures"). | Confirmed |

### Texture names

The first characters of a texture's name tell the game how to draw it:

| Name starts with | Meaning | Confidence |
|---|---|---|
| `sky` | A sky. | Confirmed |
| `*` | A liquid, drawn rippling. | Confirmed |
| `+0` to `+9` | One frame of an animation; the frames share the rest of the name. | Confirmed |
| `+a` to `+j`, in any case | One frame of a second animation, shown when the entity is switched. | Confirmed |

## Versions

The format has no version number beyond its magic, `WAD2`. Quake and
Hexen II read it alike (inferred).
