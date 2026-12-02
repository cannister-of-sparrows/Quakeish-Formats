# The Half-Life SPR format

Half-Life and the games built on it keep their sprites in `.spr`
files, written by Valve's `sprgen`: flat pictures the game draws facing
the viewer or on the screen, such as explosions, glows, muzzle flashes
and the heads-up display, each with its own colours and one or more
frames. This is a byte-level reference to version 2, the version of
every sprite the games ship.

## Conventions

- Every number is little-endian.
- Structures have no padding inside them, and each part follows the
  one before with no gaps.
- A count is a signed number of items.
- Floats are IEEE 754 binary32.
- Distances are in the game's units.

| Type | Size | Meaning |
|---|---|---|
| byte | 1 | An unsigned 8-bit number. |
| int16 | 2 | A signed 16-bit number. |
| int32 | 4 | A signed 32-bit number. |
| float32 | 4 | An IEEE 754 binary32 float. |
| char[n] | n | n bytes of ASCII, with no zero at the end. |

### Confidence

- **Confirmed:** verified.
- **Inferred:** fits everything known, but not verified.
- **Unconfirmed:** reported, but not verified.
- **Unknown:** the field's size and place are known, its meaning is
  not.

A fact with no mark is confirmed.

### Pictures

A frame's picture is `width` × `height` bytes, one byte a pixel, in
rows from the top, each row from the left, with no padding. A pixel is
a position in the sprite's `colours`. How a pixel is drawn depends on
the sprite's `texture_format` (see "Texture formats").

## Structure

```
file
├── header
├── colours
└── frames, frame_count of them
    ├── frame (type 0)
    └── frame group (any other type)
        ├── intervals
        └── frames
```

The colours start straight after the header, and the file ends after
the last frame.

## Header

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | char[4] | `magic` | `IDSP`. |
| 4 | 4 | int32 | `version` | 2. |
| 8 | 4 | int32 | `type` | How the sprite turns to face the viewer (see "Sprite types"). |
| 12 | 4 | int32 | `texture_format` | How its pixels are drawn (see "Texture formats"). |
| 16 | 4 | float32 | `radius` | A radius around the sprite's origin that holds every frame: √(⌊`width` / 2⌋² + ⌊`height` / 2⌋²). |
| 20 | 4 | int32 | `width` | The width of the widest frame, in pixels. |
| 24 | 4 | int32 | `height` | The height of the tallest frame, in pixels. |
| 28 | 4 | int32 | `frame_count` | How many frames and frame groups follow the colours. |
| 32 | 4 | float32 | `beam_length` | How far, in units, the sprite is drawn towards the viewer, along the view's direction (inferred). 0 in the games' sprites. |
| 36 | 4 | int32 | `sync_type` | How animations are timed (see "Sync types"). |

The header is 40 bytes.

## Colours

| Size | Type | Field | Meaning |
|---|---|---|---|
| 2 | int16 | `colour_count` | How many colours follow: 256. |
| 3 each | byte[3][] | `colours` | `colour_count` colours, each red, green and blue, 0 to 255. |

## Frames

`frame_count` frames and frame groups, one after another. Each starts
with its type:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | int32 | `type` | 0 for a frame; any other value for a frame group, 1 in the games' sprites (see "Frame types"). |

A frame, after its type:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | int32 | `origin_x` | How far the picture's left edge is to the right of the sprite's origin, in units: usually −⌊`width` / 2⌋. |
| 4 | 4 | int32 | `origin_y` | How far the picture's top edge is above the sprite's origin, in units: usually ⌊`height` / 2⌋. |
| 8 | 4 | int32 | `width` | The picture's width in pixels, one unit each. At most the header's `width`. |
| 12 | 4 | int32 | `height` | The picture's height in pixels, one unit each. At most the header's `height`. |

Then, from the end of the frame's `height`:

| Size | Type | Field | Meaning |
|---|---|---|---|
| `width` × `height` | byte[] | `picture` | The frame (see "Pictures"). |

A frame group, after its type:

| Size | Type | Field | Meaning |
|---|---|---|---|
| 4 | int32 | `frame_count` | How many frames the group has. |
| 4 each | float32[] | `intervals` | `frame_count` times in seconds, each the end of a frame's turn in the group's loop, counting from the start of the loop: increasing, and each above 0. The last is the loop's length. |
| varies | frame[] | `frames` | `frame_count` frames, each as a frame after its type, with no type of its own, shown in turn. |

## Values

### Sprite types

| `type` | Name | Meaning | Confidence |
|---|---|---|---|
| 0 | `vp_parallel_upright` | Faces the viewer's plane, but stays upright, turning only about z. | Inferred |
| 1 | `facing_upright` | Faces the viewer's position, but stays upright, turning only about z. | Inferred |
| 2 | `vp_parallel` | Faces the viewer's plane. | Inferred |
| 3 | `oriented` | Lies at the angles of the entity that shows it, whatever the viewer's place. | Inferred |
| 4 | `vp_parallel_oriented` | Faces the viewer's plane, turned about the view's axis by the entity's roll. | Inferred |

The names are confirmed; the meanings are inferred.

### Texture formats

| `texture_format` | Name | Meaning | Confidence |
|---|---|---|---|
| 0 | `normal` | Every pixel is drawn in its colour. | Unconfirmed |
| 1 | `additive` | Each pixel's colour is added to what is behind it, so black adds nothing. | Unconfirmed |
| 2 | `indexalpha` | Each pixel's position in the colours is its opacity, from 0, clear, to 255, solid. Every pixel is drawn in the last of the colours. | Unconfirmed |
| 3 | `alphatest` | Pixels of colour 255 are not drawn; the rest are drawn in their colours. | Inferred |

The names are confirmed; the meanings are not.

### Sync types

| `sync_type` | Meaning | Confidence |
|---|---|---|
| 0 | Every entity with the sprite runs its frame groups' loops on the same clock. | Inferred |
| 1 | Each entity with the sprite starts its loops at its own random point. | Inferred |

The game treats any value but 1 as 0 (inferred).

### Frame types

| `type` | Meaning | Confidence |
|---|---|---|
| 0 | A single frame. | Confirmed |
| 1 | A frame group. | Confirmed |
| Any other | A frame group. | Inferred |

## Versions

| Version | Magic | Written by | What differs | Confidence |
|---|---|---|---|---|
| 2 | `IDSP` | Valve's `sprgen`; Half-Life and the games built on it | The layout in this document. | Confirmed |
| 2, without colours | `IDSP` | Valve's `sprgen` given `-no16bit` | No `colour_count` and no `colours`: the frames follow the header. Nothing in the file marks this. Whether the game reads such a file is unknown. | Confirmed |
