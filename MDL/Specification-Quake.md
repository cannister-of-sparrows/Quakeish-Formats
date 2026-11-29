# The Quake MDL format

Quake, Hexen II and the games built on them keep their models in
`.mdl` files: a model's skins, texture coordinates, triangles and
frames of vertex animation. This is a byte-level reference to the
format: version 6 (magic `IDPO`), which Quake and Hexen II write;
version 3 (magic `IDPO`), from QTest; and version 50 (magic `RAPO`),
from Hexen II's mission pack.

## Conventions

- Every number is little-endian.
- Fields follow each other with no padding between them. The file has
  no offsets: each part follows the one before, and skins and frames
  vary in length, so the file is read in order.
- A count is a signed 32-bit number of items. A count below 1 occurs in
  no file.
- Floats are IEEE 754 binary32.
- A version condition starts a field's meaning: "50 only."
- Positions are in the game's units, with z up.

| Type | Size | Meaning |
|---|---|---|
| byte | 1 | An unsigned 8-bit number. |
| uint16 | 2 | An unsigned 16-bit number. |
| int32 | 4 | A signed 32-bit number. |
| float32 | 4 | An IEEE 754 binary32 float. |
| char[n] | n | n bytes holding a name (see "Names"). |
| packed vertex | 4 | A position and a normal (see "Packed vertices"). |

### Confidence

- **Confirmed:** verified.
- **Inferred:** fits everything known, but not verified.
- **Unconfirmed:** reported, but not verified.
- **Unknown:** the field's size and place are known, its meaning is
  not.

A fact with no mark is confirmed.

### Names

A frame's name is a char[16]: the name, a zero, and then whatever the
writing tool's memory held, often not zeros. The name's bytes are
printable ASCII.

### Pictures

A skin's picture is `skin_width` × `skin_height` bytes, one byte a
pixel, in rows from the top, each row from the left, with no padding.
A pixel is a position in the game's 256 colours, its palette, which the
file does not hold: Quake's and Hexen II's `gfx/palette.lmp`.

## Structure

```
file
├── header
├── skins, skin_count of them
│   ├── skin (type 0)
│   └── skin group (type 1)
│       ├── intervals
│       └── pictures
├── texture coordinates
├── triangles
└── frames, frame_count of them
    ├── frame (type 0)
    └── frame group (type 1)
        ├── intervals
        └── frames
```

The skins start straight after the header, and each part follows the
one before with no gaps. Version 6 and 50 files end after the last
frame. A few version 6 files have bytes after it, not zeros, that
belong to no part of the model (unknown).

## Header

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | char[4] | `magic` | `IDPO` for versions 3 and 6; `RAPO` for version 50. No zero. |
| 4 | 4 | int32 | `version` | 6, 3 or 50 (see "Versions"). |
| 8 | 12 | float32[3] | `scale` | How far one step of a packed vertex is along x, y and z. |
| 20 | 12 | float32[3] | `origin` | Where a packed vertex of 0, 0, 0 lies. |
| 32 | 4 | float32 | `bounding_radius` | A radius around the model's origin that holds every frame (inferred). The game does not read it (unconfirmed). |
| 36 | 12 | float32[3] | `eye_position` | Where the model's eyes are. The game does not read it (unconfirmed). |
| 48 | 4 | int32 | `skin_count` | How many skins and skin groups follow the header. |
| 52 | 4 | int32 | `skin_width` | Each skin picture's width in pixels: a multiple of 4. |
| 56 | 4 | int32 | `skin_height` | Each skin picture's height in pixels: 480 at most. |
| 60 | 4 | int32 | `vertex_count` | How many vertices each frame has. In versions 3 and 6, also how many texture coordinates there are. |
| 64 | 4 | int32 | `triangle_count` | How many triangles there are. |
| 68 | 4 | int32 | `frame_count` | How many frames and frame groups there are. |
| 72 | 4 | int32 | `sync_type` | How animations are timed (see "Sync types"). |
| 76 | 4 | int32 | `flags` | 6 and 50 only. Effects the game gives the model (see "Flags"). |
| 80 | 4 | float32 | `size` | 6 and 50 only. The average area of the model's triangles in the first frame, used to choose a cheaper way to draw it far away (unconfirmed). |
| 84 | 4 | int32 | `texture_coordinate_count` | 50 only. How many texture coordinates there are. |

The header is 76 bytes in version 3, 84 bytes in version 6 and 88
bytes in version 50 (version 3 and 50 unconfirmed).

## Skins

`skin_count` skins, one after another. Each starts with its type:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | int32 | `type` | 0 for a skin, 1 for a skin group. |

A skin, after its type:

| Size | Type | Field | Meaning |
|---|---|---|---|
| `skin_width` × `skin_height` | byte[] | `picture` | The skin (see "Pictures"). |

A skin group, after its type:

| Size | Type | Field | Meaning |
|---|---|---|---|
| 4 | int32 | `picture_count` | How many pictures the group has. |
| 4 each | float32[] | `intervals` | `picture_count` times in seconds, each the end of a picture's turn in the group's loop, counting from the start of the loop: increasing, the first above 0. |
| `skin_width` × `skin_height` each | byte[] | `pictures` | `picture_count` pictures (see "Pictures"), shown in turn. |

## Texture coordinates

`vertex_count` texture coordinates in versions 3 and 6, and
`texture_coordinate_count` in version 50. A texture coordinate:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | int32 | `on_seam` | 0, or `0x20` when the coordinate lies on the seam between the skin's front and back halves (see "Seam"). |
| 4 | 4 | int32 | `s` | Pixels from the skin's left edge. Usually 0 to `skin_width` − 1; some files hold values outside. |
| 8 | 4 | int32 | `t` | Pixels from the skin's top edge. Usually 0 to `skin_height` − 1; some files hold values outside. |

### Seam

A skin holds the model's front on its left half and its back on the
right half. On a triangle whose `faces_front` is 0, a texture
coordinate whose `on_seam` is not 0 stands for `s` + `skin_width` / 2:
the same place on the back half.

## Triangles

`triangle_count` triangles. A triangle in versions 3 and 6:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | int32 | `faces_front` | 1 when the triangle faces the front of the model, 0 when it faces the back. |
| 4 | 12 | int32[3] | `vertices` | Its three corners: each the number of a vertex, 0 to `vertex_count` − 1, and of the texture coordinate with the same number. |

A triangle in version 50 (unconfirmed):

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | int32 | `faces_front` | 1 when the triangle faces the front of the model, 0 when it faces the back. |
| 4 | 6 | uint16[3] | `vertices` | Its three corners' vertices: each 0 to `vertex_count` − 1. |
| 10 | 6 | uint16[3] | `texture_coordinates` | Its three corners' texture coordinates: each 0 to `texture_coordinate_count` − 1. |

Which order of corners faces outwards is unknown.

## Frames

`frame_count` frames, one after another. Each starts with its type:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | int32 | `type` | 0 for a frame, 1 for a frame group. |

A frame, after its type:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | packed vertex | `minimum` | The smallest packed value of any vertex on each axis. Its `normal` is unused. |
| 4 | 4 | packed vertex | `maximum` | The largest packed value of any vertex on each axis. Its `normal` is unused. |
| 8 | 16 | char[16] | `name` | 6 and 50 only. The frame's name (see "Names"), such as `stand1`. |
| 24 | 4 × `vertex_count` | packed vertex[] | `vertices` | The position and normal of each vertex in this frame. In version 3 they start at offset 8 (unconfirmed). |

A frame group, after its type:

| Size | Type | Field | Meaning |
|---|---|---|---|
| 4 | int32 | `frame_count` | How many frames the group has. |
| 4 | packed vertex | `minimum` | The smallest packed value of any vertex in any of the group's frames, on each axis. Its `normal` is unused. |
| 4 | packed vertex | `maximum` | The largest packed value of any vertex in any of the group's frames, on each axis. Its `normal` is unused. |
| 4 each | float32[] | `intervals` | `frame_count` times in seconds, each the end of a frame's turn in the group's loop, counting from the start of the loop: increasing, the first above 0. |
| varies | frame[] | `frames` | `frame_count` frames, each laid out as a frame after its type: they have no type of their own. |

### Packed vertices

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 3 | byte[3] | `position` | The vertex's place on x, y and z, in steps of `scale` from `origin`: x is `origin`[0] + `scale`[0] × `position`[0], and so on. |
| 3 | 1 | byte | `normal` | The vertex's normal, as a number in the game's table of 162 directions, 0 to 161. The file does not hold the table; Quake's source code holds it, as `anorms.h`. |

## Values

### Sync types

| Value | Meaning | Confidence |
|---|---|---|
| 0 | Every entity with the model runs its frame and skin groups' loops on the same clock. | Unconfirmed |
| 1 | Each entity with the model starts its loops at its own random point. | Unconfirmed |

Other values occur, such as `0x80000000`; the game treats any value but
1 as 0 (unconfirmed).

### Flags

Quake's flags:

| Bit | Value | Meaning | Confidence |
|---|---|---|---|
| 0 | `0x1` | A trail of fire and smoke, and a light, like a rocket's. | Unconfirmed |
| 1 | `0x2` | A trail of smoke, like a grenade's. | Unconfirmed |
| 2 | `0x4` | A trail of blood, like a gib's. | Unconfirmed |
| 3 | `0x8` | The model turns slowly about its z axis, like an item to pick up. | Unconfirmed |
| 4 | `0x10` | A green trail, split two ways. | Unconfirmed |
| 5 | `0x20` | A small trail of blood, like a zombie's gib. | Unconfirmed |
| 6 | `0x40` | An orange trail, split two ways. | Unconfirmed |
| 7 | `0x80` | A purple trail. | Unconfirmed |

When several trail bits are set, the game shows one trail: the first of
`0x4`, `0x20`, `0x10`, `0x40`, `0x1`, `0x2` and `0x80` that is set
(unconfirmed).

Hexen II's flags add these:

| Bit | Value | Meaning | Confidence |
|---|---|---|---|
| 8 | `0x100` | A yellow see-through trail spreading every way. | Unconfirmed |
| 9 | `0x200` | A blue and white see-through trail that falls. | Unconfirmed |
| 10 | `0x400` | The model has smaller copies of its skins for distance. | Unconfirmed |
| 11 | `0x800` | A black see-through trail that darkens its surroundings. | Unconfirmed |
| 12 | `0x1000` | The model is drawn see-through. | Unconfirmed |
| 13 | `0x2000` | A spray of particles going up. | Unconfirmed |
| 14 | `0x4000` | Pixels of colour 0 are not drawn. | Unconfirmed |
| 15 | `0x8000` | The model is drawn see-through, through a table of colours. | Unconfirmed |
| 16 | `0x10000` | The model always turns to face the viewer. | Unconfirmed |
| 17 | `0x20000` | Trails at the top and bottom of the model. | Unconfirmed |
| 18 | `0x40000` | The model moves slowly up and from side to side. | Unconfirmed |
| 19 | `0x80000` | A trickle of blue and white particles that fall. | Unconfirmed |
| 20 | `0x100000` | A trickle of brown particles that fall. | Unconfirmed |
| 21 | `0x200000` | White see-through particles that fall slowly. | Unconfirmed |
| 22 | `0x400000` | Dripping green acid. | Unconfirmed |
| 23 | `0x800000` | A trail of blood rain. | Unconfirmed |

Of `0x1000`, `0x4000` and `0x8000`, Hexen II applies only the first
that is set (unconfirmed). Later Quake engines read bit 14, `0x4000`,
as "pixels of colour 255 are not drawn" (unconfirmed).

### Texture coordinates on the seam

| `on_seam` | Meaning | Confidence |
|---|---|---|
| 0 | The coordinate is on one half of the skin only. | Confirmed |
| `0x20` | The coordinate lies on the seam (see "Seam"). | Confirmed |

### Skin and frame types

| `type` | Meaning | Confidence |
|---|---|---|
| 0 | A single skin, or a single frame. | Confirmed |
| 1 | A skin group, or a frame group. | Confirmed |

## Versions

| Version | Magic | Written by | What differs | Confidence |
|---|---|---|---|---|
| 3 | `IDPO` | QTest | The header ends after `sync_type`, at 76 bytes. Frames have no `name`. | Unconfirmed |
| 6 | `IDPO` | Quake and its tools; Hexen II | The layout in this document. | Confirmed |
| 50 | `RAPO` | Hexen II's mission pack, Portal of Praevus | The header has `texture_coordinate_count`, at 88 bytes. There are `texture_coordinate_count` texture coordinates, and a triangle holds 16-bit numbers of its vertices and of its texture coordinates separately. | Unconfirmed |
