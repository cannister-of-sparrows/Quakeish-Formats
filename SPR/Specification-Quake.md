# The Quake SPR format

Quake and Hexen II keep their sprites in `.spr` files: flat pictures
the game draws facing the viewer, such as explosions, bubbles and
flames, each with one or more frames. This is a byte-level reference to
version 1, the version of every sprite both games ship.

## Conventions

- Every number is little-endian.
- Structures have no padding inside them, and each part follows the
  one before with no gaps.
- A count is a signed 32-bit number of items.
- Floats are IEEE 754 binary32.
- Distances are in the game's units.

| Type | Size | Meaning |
|---|---|---|
| byte | 1 | An unsigned 8-bit number. |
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
a position in the game's 256 colours, its palette, which the file does
not hold: Quake's and Hexen II's `gfx/palette.lmp`. Pixels of colour
255 are not drawn.

## Structure

```
file
├── header
└── frames, frame_count of them
    ├── frame (type 0)
    └── frame group (any other type)
        ├── intervals
        └── frames
```

The frames start straight after the header, and the file ends after
the last frame.

## Header

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | char[4] | `magic` | `IDSP`. |
| 4 | 4 | int32 | `version` | 1. The game stops with an error at any other version. |
| 8 | 4 | int32 | `type` | How the sprite turns to face the viewer (see "Sprite types"). |
| 12 | 4 | float32 | `radius` | A radius around the sprite's origin that holds every frame: √(⌊`width` / 2⌋² + ⌊`height` / 2⌋²) (inferred). The game does not read it. |
| 16 | 4 | int32 | `width` | The width of the widest frame, in pixels. The game's box around the sprite reaches `width` / 2 units from its origin along x and y. |
| 20 | 4 | int32 | `height` | The height of the tallest frame, in pixels. The game's box around the sprite reaches `height` / 2 units from its origin along z. |
| 24 | 4 | int32 | `frame_count` | How many frames and frame groups follow the header: at least 1. The game stops with an error at 0 or less. |
| 28 | 4 | float32 | `beam_length` | How far, in units, Quake's software renderer draws the sprite towards the viewer, along the view's direction. 0 in the games' sprites. GLQuake does not read it. |
| 32 | 4 | int32 | `sync_type` | How animations are timed (see "Sync types"). |

The header is 36 bytes.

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
| 4 each | float32[] | `intervals` | `frame_count` times in seconds, each the end of a frame's turn in the group's loop, counting from the start of the loop: increasing, and each above 0. The last is the loop's length. The game stops with an error at an interval of 0 or less. |
| varies | frame[] | `frames` | `frame_count` frames, each as a frame after its type, with no type of its own, shown in turn. |

## Values

### Sprite types

| `type` | Meaning | Confidence |
|---|---|---|
| 0 | Faces the viewer's plane, but stays upright, turning only about z. Not drawn when the view looks within 1 degree of straight up or down. | Confirmed |
| 1 | Faces the viewer's position, but stays upright, turning only about z. Not drawn when the viewer is within 1 degree of straight above or below it. | Confirmed |
| 2 | Faces the viewer's plane. | Confirmed |
| 3 | Lies at the angles of the entity that shows it, whatever the viewer's place. | Confirmed |
| 4 | Faces the viewer's plane, turned about the view's axis by the entity's roll. | Confirmed |

Quake's software renderer stops with an error at any other type.
GLQuake draws type 3 as in this table, and every other type facing the
viewer's plane.

### Sync types

| `sync_type` | Meaning | Confidence |
|---|---|---|
| 0 | Every entity with the sprite runs its frame groups' loops on the same clock. | Confirmed |
| 1 | Each entity with the sprite starts its loops at its own random point, from 0 to 1 second into the clock. | Confirmed |

The game treats any value but 1 as 0.

### Frame types

| `type` | Meaning | Confidence |
|---|---|---|
| 0 | A single frame. | Confirmed |
| Any other | A frame group. The games' sprites use 1. | Confirmed |

## Versions

| Version | Magic | Written by | What differs | Confidence |
|---|---|---|---|---|
| 1 | `IDSP` | Quake and its tools; Hexen II | The layout in this document. | Confirmed |
| 32 | `IDSP` | Later Quake engines and their tools | A pixel is 4 bytes, red, green, blue and alpha, instead of a colour's position. | Unconfirmed |
