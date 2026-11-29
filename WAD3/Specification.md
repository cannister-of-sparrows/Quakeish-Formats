# The WAD3 format

Half-Life and the games built on it keep textures, pictures and fonts
in WAD3 archives, `.wad` files. This is a byte-level reference to the
format.

## Conventions

- Every number is little-endian.
- Fields follow each other with no padding between them, except where
  a table names it.
- Offsets are in bytes. An entry's offsets count from the start of the
  file; offsets inside an entry count from the start of the entry.
- A pixel is one byte: a position in the colours stored with it.

| Type | Size | Meaning |
|---|---|---|
| byte | 1 | An unsigned 8-bit number. |
| uint16 | 2 | An unsigned 16-bit number. |
| uint32 | 4 | An unsigned 32-bit number. No value in practice is above 2^31 − 1. |
| char[n] | n | n bytes holding a name (see "Names"). |

### Confidence

- **Confirmed:** verified.
- **Inferred:** fits everything known, but not verified.
- **Unconfirmed:** reported, but not verified.
- **Unknown:** the field's size and place are known, its meaning is
  not.

A fact with no mark is confirmed.

### Names

A name is a char[16]: the name, a zero, and then whatever the writing
tool's memory held, often not zeros. A name may fill all 16 bytes with
no zero. The name's bytes are printable ASCII. Names may hold lower
case; the game matches names whatever their case (inferred).

## Structure

```
file
├── header
├── entries, one after another
│   ├── texture (0x43)
│   ├── picture (0x42)
│   ├── font (0x46)
│   └── spray logo (0x40)
└── directory
    └── directory entry
```

The entries start at offset 12, straight after the header, and follow
each other with no gaps. The directory follows the last entry and ends
the file. The directory's offsets are what place the entries.

## Header

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | char[4] | `magic` | `WAD3`, with no zero. |
| 4 | 4 | uint32 | `entry_count` | How many directory entries there are. |
| 8 | 4 | uint32 | `directory_offset` | Where the directory starts. |

## Directory

`entry_count` directory entries of 32 bytes each, starting at
`directory_offset`. A directory entry:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | uint32 | `offset` | Where the entry's bytes start. |
| 4 | 4 | uint32 | `stored_length` | How many bytes the entry takes in the file. |
| 8 | 4 | uint32 | `length` | How many bytes the entry holds once unpacked. Always equal to `stored_length`. |
| 12 | 1 | byte | `type` | What the entry holds (see "Entry types"). |
| 13 | 1 | byte | `compression` | Always 0: the entry is stored as it is. Other values would mark a compressed entry (unconfirmed); none exists. |
| 14 | 2 | byte[2] | `padding` | Always zero. |
| 16 | 16 | char[16] | `name` | The entry's name. |

## Textures (type 0x43)

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 16 | char[16] | `name` | The texture's name: the directory entry's name, cut to 15 bytes and a zero when that fills all 16. Its case may differ from the directory's: `+0cstrike_ie1lt` here, `+0CSTRIKE_IE1LT` there. |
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

Then, straight after the eighth-size picture, the colours (see
"Colours").

## Pictures (type 0x42)

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | uint32 | `width` | Width in pixels. |
| 4 | 4 | uint32 | `height` | Height in pixels. |
| 8 | `width` × `height` | byte[] | `pixels` | The picture, in rows from the top, each row from the left. |

Then the colours (see "Colours").

## Fonts (type 0x46)

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | uint32 | `width` | Unknown; at least the width of the widest character. |
| 4 | 4 | uint32 | `height` | How many rows of pixels the font's picture has. |
| 8 | 4 | uint32 | `row_count` | How many rows of characters the picture holds. |
| 12 | 4 | uint32 | `row_height` | The height of each row of characters, in pixels. |
| 16 | 256 × 4 | character[256] | `characters` | One for each byte value, 0 to 255 (inferred). |
| 1040 | 256 × `height` | byte[] | `pixels` | The font's picture, always 256 pixels wide, in rows from the top. |

Then the colours (see "Colours").

A character:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 2 | uint16 | `offset` | Where the character's top-left pixel is in `pixels`: row × 256 + column. |
| 2 | 2 | uint16 | `width` | The character's width in pixels. Its height is `row_height`. |

## Spray logos (type 0x40)

A spray logo has the layout of a texture (see "Textures"). It occurs
as the entry `LOGO` in the game's `tempdecal.wad` (inferred).

## Colours

Textures, pictures and fonts each end with their colours:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 2 | uint16 | `colour_count` | 256. Some fonts hold 768 here, the colours' length in bytes, and still have 256 colours. |
| 2 | 768 | byte[256 × 3] | `colours` | 256 colours, each three bytes: red, green, blue. |
| 770 | varies | byte[] | `padding` | The rest of the entry: usually 2 zero bytes, rounding the entry's length up to a multiple of 4 (inferred). Some entries have hundreds of bytes here, often not zeros; fonts that hold 768 as their count have 64. |

## Values

### Entry types

| Type | Meaning | Confidence |
|---|---|---|
| `0x40` | A spray logo, laid out as a texture. | Inferred |
| `0x42` | A picture. | Confirmed |
| `0x43` | A texture. | Confirmed |
| `0x46` | A font. | Confirmed |

### Texture names

The first characters of a texture's name tell the game how to draw it:

| Name starts with | Meaning | Confidence |
|---|---|---|
| `{` | Pixels with value 255 are transparent. | Unconfirmed |
| `!` | A liquid, such as water. | Unconfirmed |
| `+0` to `+9` | One frame of an animation; the frames share the rest of the name. | Unconfirmed |
| `+a` to `+j` | One frame of a second animation, shown when the entity is switched. | Unconfirmed |
| `-0` to `-9` | One of a set of textures, chosen at random for each tile. | Unconfirmed |

## Versions

The format has no version number beyond its magic, `WAD3`.
