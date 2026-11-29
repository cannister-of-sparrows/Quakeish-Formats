# The JMF map format

J.A.C.K. (earlier called Jackhammer) saves its maps as `.jmf` files.
This is a byte-level reference to versions 112, 115, 119, 121 and 122
of the format.

## Conventions

- Every number is little-endian.
- Fields follow each other with no padding between them.
- A count is an int32 giving how many items follow it. A count is never
  negative.
- "119+" in a table means versions 119, 121 and 122.
- Floats and doubles may hold any bits, including NaN and infinity.

| Type | Size | Meaning |
|---|---|---|
| byte | 1 | An unsigned 8-bit number. |
| int16 | 2 | A signed 16-bit number, two's complement. |
| int32 | 4 | A signed 32-bit number, two's complement. |
| float | 4 | An IEEE 754 single-precision number. |
| double | 8 | An IEEE 754 double-precision number. |
| vector | 12 | Three floats: x, y, z. |
| colour | 4 | Four bytes: red, green, blue, alpha. |
| text | 4 + n | An int32 length n, then n bytes. |
| char[n] | n | n bytes holding a name, ended by a zero. |

### Confidence

- **Confirmed:** verified.
- **Inferred:** fits everything known, but not verified.
- **Unconfirmed:** reported, but not verified.
- **Unknown:** the field's size and place are known, its meaning is
  not.

A fact with no mark is confirmed.

### Texts

- The length counts bytes.
- A text has no trailing zero, and holds no zero byte.
- A length of −1 means the text is absent, and no bytes follow. It is
  not the same as a length of 0. No other negative length is used.
- The bytes are in the Windows code page the map was saved under, not
  UTF-8 (inferred).

### Texture names

A texture name is a char[64]: the name, a zero, and then whatever the
editor's memory held, often not zeros. The zero is always within the
64 bytes, so the longest name is 63 bytes.

## Structure

The entities run to the end of the file, with no count. The first
entity is `worldspawn`, which holds the world's solids.

```
file
├── header
├── export paths ............... 115+
├── background picture × 3 ..... 122
├── groups
├── visgroups
├── cordon
├── cameras
├── paths
│   └── node
│       └── setting
└── entity (until the end of the file)
    ├── special key
    ├── setting
    ├── visgroup id
    └── solid
        ├── visgroup id
        ├── face
        │   ├── surface
        │   └── corner
        └── patch .............. 119+
            ├── surface
            └── point × 1024
```

## Header

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | char[4] | `magic` | `JHMF` (`4A 48 4D 46`). |
| 4 | 4 | int32 | `version` | 112, 115, 119, 121 or 122. |

## Export paths (115+)

| Size | Type | Field | Meaning |
|---|---|---|---|
| 4 | int32 | `count` | 0 or 1. Whether it can be more than 1 is unconfirmed. |
| 4 + n each | text | `path` | The path the map was last exported to as `.map`. |

## Background pictures (122 only)

Three background pictures, with no count, for the front, side and top
2D views in that order (unconfirmed). Each is:

| Size | Type | Field | Meaning |
|---|---|---|---|
| 4 + n | text | `path` | The picture file; empty when none is set. |

Then, from the end of the path:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 8 | double | `scale` | The picture's scale; 1.0 when none is set. |
| 8 | 4 | int32 | `luminance` | Brightness, 0 to 255; 255 when none is set. |
| 12 | 4 | int32 | `filtering` | 0 nearest, 1 linear (unconfirmed); 1 when none is set. |
| 16 | 4 | int32 | `invert` | 1 to invert the picture's colours (unconfirmed). |
| 20 | 4 | int32 | `offset_x` | Horizontal offset from the centre. |
| 24 | 4 | int32 | `offset_y` | Vertical offset from the centre. |
| 28 | 4 | byte[4] | `padding` | Leftover memory. |

## Groups

| Size | Type | Field | Meaning |
|---|---|---|---|
| 4 | int32 | `count` | How many groups follow. |
| 20 each | group | `group` | The groups. |

A group:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | int32 | `id` | The group's id. |
| 4 | 4 | int32 | `parent_id` | The id of the group this one is inside; 0 for none (inferred). |
| 8 | 4 | int32 | `flags` | Editor flags. |
| 12 | 4 | int32 | `object_count` | How many objects the group holds. |
| 16 | 4 | colour | `colour` | The group's colour in the editor. |

## Visgroups

| Size | Type | Field | Meaning |
|---|---|---|---|
| 4 | int32 | `count` | How many visgroups follow. |

A visgroup:

| Size | Type | Field | Meaning |
|---|---|---|---|
| 4 + n | text | `name` | The visgroup's name. |

Then, from the end of the name:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | int32 | `id` | The visgroup's id. |
| 4 | 4 | colour | `colour` | The visgroup's colour in the editor. |
| 8 | 1 | byte | `visible` | 1 shown, 0 hidden. |

## Cordon

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 12 | vector | `low` | The cordon box's lowest corner. |
| 12 | 12 | vector | `high` | The cordon box's highest corner. |

## Cameras

| Size | Type | Field | Meaning |
|---|---|---|---|
| 4 | int32 | `count` | How many cameras follow. |
| 32 each | camera | `camera` | The cameras. |

A camera:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 12 | vector | `eye` | Where the camera is. |
| 12 | 12 | vector | `look` | The point it looks at. |
| 24 | 4 | int32 | `flags` | Editor flags. `0x02` marks the active camera (unconfirmed). |
| 28 | 4 | colour | `colour` | The camera's colour in the editor. |

## Paths

| Size | Type | Field | Meaning |
|---|---|---|---|
| 4 | int32 | `count` | How many paths follow. |

A path:

| Size | Type | Field | Meaning |
|---|---|---|---|
| 4 + n | text | `class_name` | The class of the nodes' entities, such as `path_corner`. |
| 4 + n | text | `name` | The base name of the nodes' entities, which are named `NAME`, `NAME_1` and so on (unconfirmed). |

Then, from the end of the name:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | int32 | `direction` | 0 one way (unconfirmed), 1 circular (unconfirmed), 2 ping-pong. |
| 4 | 4 | int32 | `flags` | Editor flags. |
| 8 | 4 | colour | `colour` | The path's colour in the editor. |
| 12 | 4 | int32 | `node_count` | How many nodes follow. |

A node:

| Size | Type | Field | Meaning |
|---|---|---|---|
| 4 + n | text | `name` | A name to use instead of the generated one; absent when not set. |
| 4 + n | text | `pass_target` | What to fire when the node is reached; absent when not set. |

Then, from the end of the pass target:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 12 | vector | `position` | Where the node is. |
| 12 | 12 | vector | `angles` | Pitch, yaw, roll (unconfirmed order). |
| 24 | 4 | int32 | `flags` | Editor flags. |
| 28 | 4 | colour | `colour` | The node's colour in the editor. |
| 32 | 4 | int32 | `setting_count` | How many settings follow. |
| 36 | 8 + n each | text, text | `key`, `value` | The settings. |

## Entities

| Size | Type | Field | Meaning |
|---|---|---|---|
| 4 + n | text | `class_name` | The entity's class. |

Then, from the end of the class name:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 12 | vector | `origin` | The origin of a point entity; zeros for a brush entity. |
| 12 | 4 | int32 | `flags` | Editor flags. |
| 16 | 4 | int32 | `group_id` | The group the entity is in; 0 for none (inferred). |
| 20 | 4 | int32 | `root_group_id` | The outermost group it is in; 0 for none (inferred). |
| 24 | 4 | colour | `colour` | The entity's colour in the editor. |

Then the special keys, as texts, with no count: 1 in 112, 4 in 115, 12
in 119, 13 in 121 and 122. Each is the name of the key that plays a
role for the entity's class, as the game's FGD defines it (inferred).
The values of these keys are in the settings. The slots usually hold:

| Slot | Name | Versions |
|---|---|---|
| 1 | `spawnflags`, or absent | all |
| 2 to 4 | `origin`, `angles`, `scale` | 115+ |
| 5 to 6 | `targetname`, `target` | 119+ |
| 7 | `skyname` | 119+ |
| 8 to 12 | `model`, `model`, `texture`, `model`, `model` | 119+ |
| 13 | `script` | 121+ |

Then the entity's state, 48 bytes in 112 and 80 bytes in 115+:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | int32 | `spawnflags` | The entity's spawnflags. |
| 4 | 12 | vector | `angles` | The entity's angles. |
| 16 | 4 | int32 | `rendering` | How the editor draws it (see "Rendering values"). |
| 20 | 4 | colour | `render_colour` | The render colour. |
| 24 | 4 | int32 | `render_mode` | The render mode. |
| 28 | 4 | int32 | `render_effect` | The render effect. |
| 32 | 2 | int16 | `body` | The model's body. |
| 34 | 2 | int16 | `skin` | The model's skin. |
| 36 | 4 | int32 | `sequence` | The model's sequence. |
| 40 | 4 | float | `frame_rate` | The frame rate; 10.0 by default. |
| 44 | 4 | float | `scale` | The scale; 1.0 by default. |
| 48 | 4 | float | `radius` | 115+. The radius. |
| 52 | 28 | byte[28] | `unknown` | 115+. Unknown; always zero. |

These copy values that are also in the settings.

Then:

| Size | Type | Field | Meaning |
|---|---|---|---|
| 4 | int32 | `setting_count` | How many settings follow. |
| 8 + n each | text, text | `key`, `value` | The entity's keys and values. |
| 4 | int32 | `visgroup_id_count` | How many visgroup ids follow. |
| 4 each | int32 | `visgroup_id` | The visgroups the entity is in. |
| 4 | int32 | `solid_count` | How many solids follow; 0 for a point entity. |
| varies | solid | `solid` | The solids. |

## Solids

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | int32 | `patch_count` | 119+. How many patches follow the faces: 0 or 1. Also read as a type, 2 being an "overlay" with a layout of its own (unconfirmed). |
| 0 | 4 | byte[4] | `unknown` | 112 and 115. Unknown; usually zero. |
| 4 | 4 | int32 | `flags` | Editor flags. |
| 8 | 4 | int32 | `group_id` | The group the solid is in; 0 for none (inferred). |
| 12 | 4 | int32 | `root_group_id` | The outermost group it is in; 0 for none (inferred). |
| 16 | 4 | colour | `colour` | The solid's colour in the editor. |

Then:

| Size | Type | Field | Meaning |
|---|---|---|---|
| 4 | int32 | `visgroup_id_count` | How many visgroup ids follow. |
| 4 each | int32 | `visgroup_id` | The visgroups the solid is in. |
| 4 | int32 | `face_count` | How many faces follow. |
| varies | face | `face` | The faces. |
| varies | patch | `patch` | 119+. As many patches as `patch_count`. |

## Faces

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | int32 | `flags` | Editor flags. |
| 4 | 4 | int32 | `corner_count` | How many corners follow the plane. |
| 8 | 124 or 128 | surface | `surface` | The face's texture. |

Then, from the end of the surface:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 12 | vector | `normal` | The plane's normal, pointing out of the solid. |
| 12 | 4 | float | `distance` | normal · point, for any corner. |
| 16 | 4 | int32 | `axis` | 0, 1 or 2 for a face marked as lying along x, y or z; otherwise 3. A face along an axis may still hold 3. |
| 20 | 24 each | corner | `corner` | The corners, counter-clockwise seen from the front. |

A corner:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 12 | vector | `point` | The corner. |
| 12 | 4 | float | `u` | The texture's u coordinate at the corner. |
| 16 | 4 | float | `v` | The texture's v coordinate at the corner. |
| 20 | 4 | int32 | `selection` | 0 none, 1 corner selected, 2 the midpoint to the next corner selected (unconfirmed). |

## Patches (119+)

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | int32 | `width` | Points used along the first index, 0 to 32. |
| 4 | 4 | int32 | `height` | Points used along the second index, 0 to 32. |
| 8 | 128 | surface | `surface` | The patch's texture. |
| 136 | 4 | byte[4] | `unknown` | Unknown; zero. |
| 140 | 1024 × 36 | point[1024] | `points` | A 32 by 32 grid. Point k is at (k / 32, k mod 32). Points outside `width` by `height` are zero. |

A point:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 12 | vector | `position` | The point. |
| 12 | 12 | vector | `normal` | The surface normal at the point. |
| 24 | 4 | float | `u` | The texture's u coordinate. |
| 28 | 4 | float | `v` | The texture's v coordinate. |
| 32 | 4 | int32 | `selection` | 1 when selected (unconfirmed). |

## Surfaces

124 bytes in 112 and 115, 128 bytes in 119+.

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 12 | vector | `u_axis` | The texture's u axis. |
| 12 | 4 | float | `u_shift` | The shift along u, in texture pixels. |
| 16 | 12 | vector | `v_axis` | The texture's v axis. |
| 28 | 4 | float | `v_shift` | The shift along v. |
| 32 | 4 | float | `u_scale` | The scale along u. |
| 36 | 4 | float | `v_scale` | The scale along v. |
| 40 | 4 | float | `rotation` | The rotation, in degrees. |
| 44 | 4 | int32 | `alignment` | Bit `0x01` world aligned, bit `0x02` face aligned (unconfirmed). |
| 48 | 4 | int32 | `value` | The Quake 2 "Value". |
| 52 | 4 | int32 | `unknown` | Unknown; usually 0 or 16. A lightmap scale (unconfirmed). |
| 56 | 4 | int32 | `contents` | The Quake 2 "Contents". |
| 60 | 4 | int32 | `surface_flags` | 119+. The Quake 2 "Surface Flags". |
| 64 | 64 | char[64] | `texture` | The texture name. At offset 60 in 112 and 115. |

That 112 and 115 leave out `surface_flags` rather than `contents` is
inferred.

## Values

### Editor flags

| Bit | Meaning | Confidence |
|---|---|---|
| `0x01` | A point entity. | Unconfirmed |
| `0x02` | Selected. | Confirmed |
| `0x08` | Hidden. | Unconfirmed |
| `0x10` | On an entity: drawn with a render mode other than normal. | Unconfirmed |
| `0x10` | On a face. | Unknown |
| `0x20` | The `worldspawn` entity. | Confirmed |
| `0x40` | A `weapon_` or `item_` entity. | Unconfirmed |
| `0x80` | A `path_` entity. | Unconfirmed |
| `0x200` | On a solid. | Unknown |
| `0x400` | On a solid. | Unknown |
| `0x800` | On an entity. | Unknown |
| `0x8000` | On an entity; related to models. | Unknown |

### Rendering values

| Value | Meaning | Confidence |
|---|---|---|
| `0x0` | Unknown. | Unknown |
| `0x25` | Render modes 3 and 5. | Unconfirmed |
| `0x100` | Normal, render mode 0. | Unconfirmed |
| `0x1065` | Unknown. | Unknown |
| `0x1165` | Unknown. | Unknown |
| `0x40065` | Render modes 1 and 2. | Unconfirmed |
| `0x40165` | Render mode 4. | Inferred |

## Versions

| Part | 112 | 115 | 119 | 121 | 122 |
|---|---|---|---|---|---|
| Export paths | no | yes | yes | yes | yes |
| Background pictures | no | no | no | no | yes |
| Special keys per entity | 1 | 4 | 12 | 13 | 13 |
| Entity state | 48 bytes | 80 | 80 | 80 | 80 |
| Solid's first 4 bytes | unknown | unknown | patch count | patch count | patch count |
| Patches | no | no | yes | yes | yes |
| Surface | 124 bytes | 124 | 128 | 128 | 128 |

| Version | Written by | Confidence |
|---|---|---|
| 112 | Jackhammer 1.0.155 | Unconfirmed |
| 115 | Jackhammer 1.1.500 and 1.1.700 | Unconfirmed |
| 119 | Jackhammer 1.1.855 | Confirmed |
| 121 | J.A.C.K. 1.1.1064 | Confirmed |
| 122 | J.A.C.K. 1.1.3773 | Confirmed |

Other versions from 110 to 118 may exist (unconfirmed).
