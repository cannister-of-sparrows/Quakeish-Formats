# The RMF map format

Worldcraft and Hammer, Valve's editors for Half-Life, save their maps
as `.rmf` files, and J.A.C.K. exports them. This is a byte-level
reference to versions 1.8, 2.2 and 3.7 of the format.

## Conventions

- Every number is little-endian.
- Fields follow each other with no padding between them.
- A count is an int32 giving how many items follow it. A count is never
  negative.
- "2.2+" in a table means versions 2.2 and 3.7.
- Floats may hold any bits, including NaN and infinity.

| Type | Size | Meaning |
|---|---|---|
| byte | 1 | An unsigned 8-bit number. |
| int16 | 2 | A signed 16-bit number, two's complement. |
| int32 | 4 | A signed 32-bit number, two's complement. |
| float | 4 | An IEEE 754 single-precision number. |
| vector | 12 | Three floats: x, y, z. |
| short text | 1 + n | A byte n, then n bytes (see "Short texts"). |
| char[n] | n | n bytes holding a name, ended by a zero (see "Fixed-length names"). |

### Confidence

- **Confirmed:** verified.
- **Inferred:** fits everything known, but not verified.
- **Unconfirmed:** reported, but not verified.
- **Unknown:** the field's size and place are known, its meaning is
  not.

A fact with no mark is confirmed.

### Short texts

- The length byte counts every byte that follows, the ending zero
  among them.
- The bytes are the text and then one zero, so the length byte is
  never 0. The text may be empty: a length of 1 holds only the zero. A
  short text holds no other zero and has nothing after its zero.
- The longest text is 254 bytes.
- The bytes are in the Windows code page the map was saved under
  (inferred).

### Fixed-length names

A fixed-length name is the text, a zero, and then whatever the
editor's memory held, often not zeros. The zero is always within the
field.

## Structure

Objects nest: every object has a list of child objects, which come
before the fields its kind adds. The first object is the world.

```
file
├── header
├── visgroups
├── world (object)
│   ├── child objects
│   ├── entity data
│   └── paths
│       └── node
│           └── setting
└── camera block (optional)
    └── camera

object
├── kind, visgroup id, colour
├── child objects
└── what its kind adds:
    ├── world ..... entity data, paths
    ├── group ..... nothing
    ├── solid ..... faces
    └── entity .... entity data, flags, origin
```

## Header

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | float | `version` | 1.8 (`0x3FE66666`), 2.2 (`0x400CCCCD`) or 3.7 (`0x406CCCCD`). The bits are exact. |
| 4 | 3 | char[3] | `magic` | `RMF`, with no zero. |

## Visgroups

| Size | Type | Field | Meaning |
|---|---|---|---|
| 4 | int32 | `count` | How many visgroups follow. |
| 140 each | visgroup | `visgroup` | The visgroups. |

A visgroup:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 128 | char[128] | `name` | The visgroup's name. |
| 128 | 3 | byte[3] | `colour` | Red, green, blue. |
| 131 | 1 | byte | `unknown` | Unknown; 0 or 255. |
| 132 | 4 | int32 | `id` | The visgroup's id, as objects name it. |
| 136 | 1 | byte | `shown` | 1 shown, 0 hidden. |
| 137 | 3 | byte[3] | `padding` | Leftover memory. |

## Objects

Every object starts with:

| Size | Type | Field | Meaning |
|---|---|---|---|
| 1 + n | short text | `kind` | `CMapWorld`, `CMapGroup`, `CMapSolid` or `CMapEntity`. |

Then, from the end of the kind:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | int32 | `visgroup_id` | The visgroup the object is in; 0 for none. |
| 4 | 3 | byte[3] | `colour` | Red, green, blue. |
| 7 | 4 | int32 | `child_count` | How many child objects follow. |
| 11 | varies | object | `child` | The child objects, each a whole object. |

Then the fields its kind adds, after the last child.

Only the first object is a world, and no other object is one. A solid
has no children in practice, but has the count.

### World

| Size | Type | Field | Meaning |
|---|---|---|---|
| varies | entity data | `entity_data` | The world's class and settings; the class is `worldspawn`. |
| 4 | int32 | `path_count` | How many paths follow. |
| varies | path | `path` | The paths. |

### Group

A group adds nothing.

### Solid

| Size | Type | Field | Meaning |
|---|---|---|---|
| 4 | int32 | `face_count` | How many faces follow. |
| varies | face | `face` | The faces. |

### Entity

| Size | Type | Field | Meaning |
|---|---|---|---|
| varies | entity data | `entity_data` | The entity's class and settings. |

Then, from the end of the entity data:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 2 | int16 | `flags` | Flags (see "Entity flags"). |
| 2 | 12 | vector | `origin` | The origin of a point entity. |
| 14 | 4 | byte[4] | `unknown` | Unknown; always zero. |

A brush entity's solids are its children.

## Entity data

| Size | Type | Field | Meaning |
|---|---|---|---|
| 1 + n | short text | `class_name` | The entity's class. |

Then, from the end of the class name:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | int32 | `angle` | 1.8: the entity's angle in degrees, 0 to 359, with −1 for up and −2 for down (inferred). 2.2+: always 0. |
| 4 | 4 | int32 | `spawnflags` | The entity's spawnflags. |
| 8 | 4 | int32 | `setting_count` | How many settings follow. |
| 12 | varies | short text, short text | `key`, `value` | The settings. |

Then, from the end of the settings:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 12 | byte[12] | `unknown` | Unknown; always zero. |

## Faces

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 260 | char[260] | `texture` | The texture name. J.A.C.K. writes `03 00 00 00` in the last 4 bytes, and some readers take those 4 bytes as a field of their own. |
| 260 | 20 or 44 | float[5] or float[11] | `alignment` | The texture alignment (see "Alignment"): 20 bytes in 1.8, 44 in 2.2+. |

Then, from the end of the alignment:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | int32 | `unknown_1` | Unknown; 0 or 1, set on single faces. |
| 4 | 4 | int32 | `unknown_2` | Unknown; always zero. |
| 8 | 4 | int32 | `unknown_3` | Unknown; always zero. |
| 12 | 4 | int32 | `unknown_4` | Unknown; 0 or 16. A lightmap scale (unconfirmed). |
| 16 | 4 | int32 | `corner_count` | How many corners follow; may be 0. |
| 20 | 12 each | vector | `corner` | The corners, clockwise seen from outside the solid. |

Then, from the end of the corners:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 36 | vector[3] | `plane` | Three points on the face's plane, clockwise seen from outside the solid; usually three of the corners. |

### Alignment

In 1.8:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | float | `rotation` | The rotation, in degrees. |
| 4 | 4 | float | `s_shift` | The shift along s, in texels. |
| 8 | 4 | float | `t_shift` | The shift along t, in texels. |
| 12 | 4 | float | `s_scale` | World units per texel along s. |
| 16 | 4 | float | `t_scale` | World units per texel along t. |

In 2.2+:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 12 | vector | `s_axis` | The texture's s axis. |
| 12 | 4 | float | `s_shift` | The shift along s, in texels. |
| 16 | 12 | vector | `t_axis` | The texture's t axis. |
| 28 | 4 | float | `t_shift` | The shift along t, in texels. |
| 32 | 4 | float | `rotation` | The rotation, in degrees; already applied to the axes. |
| 36 | 4 | float | `s_scale` | World units per texel along s. |
| 40 | 4 | float | `t_scale` | World units per texel along t. |

## Paths

A path:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 128 | char[128] | `name` | The base name of the nodes' entities. |
| 128 | 128 | char[128] | `class_name` | The class of the nodes' entities, such as `path_corner`. |
| 256 | 4 | int32 | `direction` | 0 one way, 1 circular (unconfirmed), 2 ping-pong. |
| 260 | 4 | int32 | `node_count` | How many nodes follow. |

A node:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 12 | vector | `position` | Where the node is. |
| 12 | 4 | int32 | `id` | The node's id within its path, from 1 (inferred). |
| 16 | 128 | char[128] | `name` | The node's name. |
| 144 | 4 | int32 | `setting_count` | How many settings follow. |
| 148 | varies | short text, short text | `key`, `value` | The settings. |

## Camera block

The camera block is optional. When it is there, it ends the file.

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 8 | char[8] | `magic` | `DOCINFO` and a zero. |
| 8 | 4 | float | `camera_version` | Always 0.2 (`0x3E4CCCCD`) (inferred meaning). |
| 12 | 4 | int32 | `active_camera` | The index of the active camera; −1 for none (inferred). |
| 16 | 4 | int32 | `camera_count` | How many cameras follow. |
| 20 | 24 each | camera | `camera` | The cameras. |

A camera:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 12 | vector | `eye` | Where the camera is. |
| 12 | 12 | vector | `look` | The point it looks at. |

## Values

### Entity flags

| Bit | Meaning | Confidence |
|---|---|---|
| `0x01` | Unknown. | Unknown |
| `0x02` | A point entity. A brush-class entity has 0, even with no solids. | Inferred |

The second byte is always zero.

## Versions

| Part | 1.8 | 2.2 | 3.7 |
|---|---|---|---|
| Face alignment | 5 floats | 11 floats | 11 floats |
| Entity data's `angle` | the angle | 0 | 0 |

Everything else is the same in every version, the camera block's
being optional included. J.A.C.K. writes 2.2.
