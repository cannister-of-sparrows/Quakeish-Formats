# The Half-Life MDL format

Half-Life and the games built on it keep their models in `.mdl` files,
written by Valve's `studiomdl`: a model's bones, animations, meshes and
textures. A model can span three kinds of file: the model file, a
texture file `NAMEt.mdl`, and sequence group files `NAME01.mdl`,
`NAME02.mdl` and so on. This is a byte-level reference to version 10,
the version of every model the games ship but one.

## Conventions

- Every number is little-endian.
- An offset is in bytes from the start of the file that holds it,
  except where a field says otherwise.
- Structures have no padding inside them. Between sections a file may
  have up to 3 bytes of padding, of zeros, where a section names it.
- A count is a signed 32-bit number of items. A count of 0 means the
  part is absent; its offset may still point anywhere.
- Floats are IEEE 754 binary32.
- Positions are in the game's units, with z up. Angles are in radians,
  except where a field says degrees.

| Type | Size | Meaning |
|---|---|---|
| byte | 1 | An unsigned 8-bit number. |
| int16 | 2 | A signed 16-bit number. |
| uint16 | 2 | An unsigned 16-bit number. |
| int32 | 4 | A signed 32-bit number. |
| float32 | 4 | An IEEE 754 binary32 float. |
| vector | 12 | Three float32: x, y and z. |
| char[n] | n | n bytes holding a name (see "Names"). |

### Confidence

- **Confirmed:** verified.
- **Inferred:** fits everything known, but not verified.
- **Unconfirmed:** reported, but not verified.
- **Unknown:** the field's size and place are known, its meaning is
  not.

A fact with no mark is confirmed.

### Names

A name is a char array: the name, a zero, and then zeros to the end of
the array; in a few bones' names, other bytes follow the zero
(unknown). A name may fill the array with no zero. A file path in a
name uses backslashes, such as `models\scientist01.mdl`.

## Structure

```
model file
├── header
├── bones
├── bone controllers
├── attachments
├── hit boxes
├── animations of the sequences in group 0
│   ├── animation, one for each bone of each blend
│   └── channel data
├── sequences
├── events and pivots, sequence by sequence
├── sequence groups
├── transitions
├── body parts
├── models
├── each model's data
│   ├── vertex bones, normal bones, vertices, normals
│   ├── meshes
│   └── each mesh's triangle commands
├── textures
├── skins
└── pictures and colours

texture file
├── header
├── textures
├── skins
└── pictures and colours

sequence group file
├── sequence group header
└── animations of the sequences in this group
```

The sections are in the order shown, each straight after the one
before, apart from the padding the sections name. The header's offsets
are what place the sections. A few files have bytes after the
header that no offset places (unknown). A model whose textures are in a
texture file has no textures, skins or pictures of its own: its six
texture fields are 0, and the texture file's header has only those six
fields set.

## Header

The model file and the texture file start with this header:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | char[4] | `magic` | `IDST`, with no zero. |
| 4 | 4 | int32 | `version` | 10. |
| 8 | 64 | char[64] | `name` | The file's path when it was compiled, such as `scientist.mdl` or a full path. In a texture file, empty. |
| 72 | 4 | int32 | `length` | The file's length in bytes. |
| 76 | 12 | vector | `eye_position` | Where the model's eyes are. |
| 88 | 12 | vector | `minimum` | The box a monster with the model moves in: its lowest corner (unconfirmed). |
| 100 | 12 | vector | `maximum` | That box's highest corner (unconfirmed). |
| 112 | 12 | vector | `clip_minimum` | The box the game clips the model to: its lowest corner (unconfirmed). |
| 124 | 12 | vector | `clip_maximum` | That box's highest corner (unconfirmed). |
| 136 | 4 | int32 | `flags` | Effects the game gives the model (see "Model flags"). |
| 140 | 4 | int32 | `bone_count` | How many bones there are. |
| 144 | 4 | int32 | `bone_offset` | Where the bones start. |
| 148 | 4 | int32 | `bone_controller_count` | How many bone controllers there are. |
| 152 | 4 | int32 | `bone_controller_offset` | Where they start. |
| 156 | 4 | int32 | `hitbox_count` | How many hit boxes there are. |
| 160 | 4 | int32 | `hitbox_offset` | Where they start. |
| 164 | 4 | int32 | `sequence_count` | How many sequences there are. |
| 168 | 4 | int32 | `sequence_offset` | Where they start. |
| 172 | 4 | int32 | `sequence_group_count` | How many sequence groups there are: at least 1 in a model file. |
| 176 | 4 | int32 | `sequence_group_offset` | Where they start. |
| 180 | 4 | int32 | `texture_count` | How many textures there are. |
| 184 | 4 | int32 | `texture_offset` | Where they start. |
| 188 | 4 | int32 | `texture_data_offset` | Where the first texture's picture starts. |
| 192 | 4 | int32 | `skin_reference_count` | How many textures each skin names: the columns of the skin table. |
| 196 | 4 | int32 | `skin_family_count` | How many skins there are: the rows of the skin table. |
| 200 | 4 | int32 | `skin_offset` | Where the skin table starts. |
| 204 | 4 | int32 | `body_part_count` | How many body parts there are. |
| 208 | 4 | int32 | `body_part_offset` | Where they start. |
| 212 | 4 | int32 | `attachment_count` | How many attachments there are. |
| 216 | 4 | int32 | `attachment_offset` | Where they start. |
| 220 | 4 | int32 | `sound_table` | Always 0 (unknown). |
| 224 | 4 | int32 | `sound_offset` | Always 0 (unknown). |
| 228 | 4 | int32 | `sound_groups` | Always 0 (unknown). |
| 232 | 4 | int32 | `sound_group_offset` | Always 0 (unknown). |
| 236 | 4 | int32 | `transition_count` | How many transition nodes there are. |
| 240 | 4 | int32 | `transition_offset` | Where the transition table starts. |

## Bones

`bone_count` bones of 112 bytes, from `bone_offset`. A bone:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 32 | char[32] | `name` | The bone's name, such as `Bip01 Spine`. |
| 32 | 4 | int32 | `parent` | The bone this one hangs from, or −1 for none. A parent comes before its children. |
| 36 | 4 | int32 | `flags` | Always 0 (unknown). |
| 40 | 24 | int32[6] | `bone_controllers` | For each channel (see "Channels"), the bone controller that moves it, or −1 for none. |
| 64 | 24 | float32[6] | `values` | For each channel, the bone's value in its rest pose. |
| 88 | 24 | float32[6] | `scales` | For each channel, how much one step of an animation value moves it. |

### Channels

A bone moves in six channels, always in this order: position on x, y
and z, in units, then rotation about x, y and z, in radians. A bone's
rotation applies x first, then y, then z, about fixed axes (inferred).
Its position and rotation are relative to its parent.

## Bone controllers

`bone_controller_count` bone controllers of 24 bytes, from
`bone_controller_offset`. A bone controller:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | int32 | `bone` | The bone it moves. |
| 4 | 4 | int32 | `type` | The channel it moves, and whether it wraps (see "Motion types"). |
| 8 | 4 | float32 | `start` | The value at one end of its range: degrees for a rotation, units for a position. |
| 12 | 4 | float32 | `end` | The value at the other end. |
| 16 | 4 | int32 | `rest` | Always 0 (unknown). |
| 20 | 4 | int32 | `index` | Which of the entity's controllers drives it: 0 to 3, or 4 for the mouth. |

## Attachments

`attachment_count` attachments of 88 bytes, from `attachment_offset`.
An attachment is a point on a bone, such as the end of a gun:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 32 | char[32] | `name` | Always empty (unknown). |
| 32 | 4 | int32 | `type` | Always 0 (unknown). |
| 36 | 4 | int32 | `bone` | The bone it is on. |
| 40 | 12 | vector | `origin` | Where it is, in the bone's space. |
| 52 | 36 | vector[3] | `vectors` | Always zeros (unknown). |

## Hit boxes

`hitbox_count` hit boxes of 32 bytes, from `hitbox_offset`. A hit box:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | int32 | `bone` | The bone it moves with. |
| 4 | 4 | int32 | `group` | Which part of the body a hit counts as, such as 1 for the head (unconfirmed). |
| 8 | 12 | vector | `minimum` | Its lowest corner, in the bone's space. |
| 20 | 12 | vector | `maximum` | Its highest corner, in the bone's space. |

## Animations

A sequence's animation is `blend_count` × `bone_count` animations of
12 bytes, from the sequence's `animation_offset`: every bone of the
first blend, then every bone of the second, and so on. The animations
of the sequences in group 0 are in the model file, sequence after
sequence, before the sequences themselves; those of a sequence in
another group are in that group's file. An animation:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 12 | uint16[6] | `offsets` | For each channel, where its data starts, counting from the start of this animation; 0 when the channel keeps its rest value throughout. |

After a sequence's animations come their channels' data, in the order
of the animations and their channels, then 0 or 2 bytes of padding to a
multiple of 4.

### Channel data

A channel's data is runs, one after another, until their `total`s
cover the sequence's `frame_count`; in a few channels the last run
covers more. A run:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 1 | byte | `valid` | How many values the run holds: at least 1. |
| 1 | 1 | byte | `total` | How many frames the run covers: at least `valid`, apart from a few runs where it is less. |
| 2 | 2 × `valid` | int16[] | `values` | The values of its first `valid` frames. Its later frames repeat the last value. |

A channel's value in a frame is its bone's `values` entry plus the
run's value times the bone's `scales` entry, plus the adjustment of the
bone controller that moves it, if any.

## Sequences

`sequence_count` sequences of 176 bytes, from `sequence_offset`. A
sequence is one animation, such as walking:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 32 | char[32] | `name` | The sequence's name, such as `walk`. |
| 32 | 4 | float32 | `frames_per_second` | How many frames it plays a second. |
| 36 | 4 | int32 | `flags` | See "Sequence flags". |
| 40 | 4 | int32 | `activity` | The game's number for what the sequence shows, such as walking, or 0 for none. |
| 44 | 4 | int32 | `activity_weight` | How often the game picks it among sequences of the same activity. |
| 48 | 4 | int32 | `event_count` | How many events it has. |
| 52 | 4 | int32 | `event_offset` | Where they start. |
| 56 | 4 | int32 | `frame_count` | How many frames it has. |
| 60 | 4 | int32 | `pivot_count` | How many pivots it has. |
| 64 | 4 | int32 | `pivot_offset` | Where they start. |
| 68 | 4 | int32 | `motion_type` | Which channels of the root bone the game keeps still (see "Motion types"). |
| 72 | 4 | int32 | `motion_bone` | Always 0 (unknown). |
| 76 | 12 | vector | `linear_movement` | How far the root moves over the whole sequence. |
| 88 | 4 | int32 | `automove_position_offset` | Always 0 (unknown). |
| 92 | 4 | int32 | `automove_angle_offset` | Always 0 (unknown). |
| 96 | 12 | vector | `minimum` | The lowest corner of a box around every frame. |
| 108 | 12 | vector | `maximum` | That box's highest corner. |
| 120 | 4 | int32 | `blend_count` | How many blends it has: 1, 2, 3 or 9 in the games' models. |
| 124 | 4 | int32 | `animation_offset` | Where its animations start: in the model file for group 0, else in the group's file, counting from its start. |
| 128 | 8 | int32[2] | `blend_types` | For each of two blend axes, the motion type it varies (see "Motion types"). |
| 136 | 8 | float32[2] | `blend_starts` | For each blend axis, the value at the first blend. |
| 144 | 8 | float32[2] | `blend_ends` | For each blend axis, the value at the last blend. |
| 152 | 4 | int32 | `blend_parent` | Always 0 (unknown). |
| 156 | 4 | int32 | `sequence_group` | The sequence group that holds its animations. |
| 160 | 4 | int32 | `entry_node` | The transition node it starts at, counting from 1, or 0 for none. |
| 164 | 4 | int32 | `exit_node` | The transition node it ends at, counting from 1, or 0 for none. |
| 168 | 4 | int32 | `node_flags` | 1 when the sequence may also play backwards, from `exit_node` to `entry_node`. |
| 172 | 4 | int32 | `next_sequence` | Always 0 (unknown). |

With 2 blends, the game mixes the first and second by the entity's
first blending value (unconfirmed). How it uses 3 and 9 blends is
unknown.

## Events

After the sequences, for each sequence in turn, its events and then its
pivots. `event_count` events of 76 bytes, from the sequence's
`event_offset`. An event:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | int32 | `frame` | The frame it happens at, counting from the sequence's first. |
| 4 | 4 | int32 | `event` | The game's number for what happens; 5000 and above are for the game's client. |
| 8 | 4 | int32 | `type` | Always 0 (unknown). |
| 12 | 64 | char[64] | `options` | Text the event uses, such as a sound's path. |

## Pivots

`pivot_count` pivots of 20 bytes, from the sequence's `pivot_offset`. A
pivot:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 12 | vector | `origin` | A point the sequence turns about, such as a foot (unconfirmed). |
| 12 | 4 | int32 | `start` | The first frame it applies to. |
| 16 | 4 | int32 | `end` | The last frame it applies to. |

## Sequence groups

`sequence_group_count` sequence groups of 104 bytes, from
`sequence_group_offset`. Group 0 is the model file itself; group N is
the file `NAME0N.mdl`, with N in two digits. A sequence group:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 32 | char[32] | `label` | `default` for group 0; the group's name or empty for others. |
| 32 | 64 | char[64] | `name` | Empty for group 0; for others, the path of its file, such as `models\scientist01.mdl`. |
| 96 | 4 | int32 | `cache` | Always 0. The game keeps a pointer here while it runs (unconfirmed). |
| 100 | 4 | int32 | `data` | Always 0 (unknown). |

## Transitions

`transition_count` × `transition_count` bytes from `transition_offset`,
in rows, then 0 to 3 bytes of padding to a multiple of 4. The byte in
row A, column B, counting from 1, is the node to pass through next on
the way from node A to node B, or 0 for none.

## Body parts

`body_part_count` body parts of 76 bytes, from `body_part_offset`. A
body part is a slot that holds one of several models, such as a head
with or without a helmet:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 64 | char[64] | `name` | The body part's name. |
| 64 | 4 | int32 | `model_count` | How many models it chooses between. |
| 68 | 4 | int32 | `base` | The product of the `model_count`s of the body parts before it. An entity's body number B chooses model (B / `base`) mod `model_count`. |
| 72 | 4 | int32 | `model_offset` | Where its models start. |

## Models

The models of every body part, from the first body part's
`model_offset`. A model, 112 bytes:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 64 | char[64] | `name` | The model's name, such as `scientist_reference`. |
| 64 | 4 | int32 | `type` | Always 0 (unknown). |
| 68 | 4 | float32 | `bounding_radius` | Always 0 (unknown). |
| 72 | 4 | int32 | `mesh_count` | How many meshes it has. |
| 76 | 4 | int32 | `mesh_offset` | Where they start. |
| 80 | 4 | int32 | `vertex_count` | How many vertices it has. |
| 84 | 4 | int32 | `vertex_bone_offset` | Where its vertices' bones start. |
| 88 | 4 | int32 | `vertex_offset` | Where its vertices start. |
| 92 | 4 | int32 | `normal_count` | How many normals it has. |
| 96 | 4 | int32 | `normal_bone_offset` | Where its normals' bones start. |
| 100 | 4 | int32 | `normal_offset` | Where its normals start. |
| 104 | 4 | int32 | `group_count` | Always 0 (unknown). |
| 108 | 4 | int32 | `group_offset` | Always 0 (unknown). |

After the models, each model's data in turn:

| Size | Type | Field | Meaning |
|---|---|---|---|
| `vertex_count` | byte[] | `vertex_bones` | For each vertex, the bone it moves with. |
| 0 to 3 | byte[] | padding | Zeros, to a multiple of 4. |
| `normal_count` | byte[] | `normal_bones` | For each normal, the bone it turns with. |
| 0 to 3 | byte[] | padding | Zeros, to a multiple of 4. |
| 12 each | vector[] | `vertices` | `vertex_count` vertices, each in its bone's space. |
| 12 each | vector[] | `normals` | `normal_count` normals, each in its bone's space: those of the first mesh, then the second, and so on. |
| 20 each | mesh[] | `meshes` | `mesh_count` meshes (see "Meshes"). |
| varies | | | Each mesh's triangle commands (see "Triangle commands"). |

## Meshes

A mesh, 20 bytes:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | int32 | `triangle_count` | How many triangles its commands make. |
| 4 | 4 | int32 | `command_offset` | Where its triangle commands start. |
| 8 | 4 | int32 | `skin_reference` | Which column of the skin table gives its texture. |
| 12 | 4 | int32 | `normal_count` | How many of the model's normals are this mesh's. |
| 16 | 4 | int32 | `normal_offset` | Always 0 (unknown). |

## Triangle commands

A mesh's triangles are commands, one after another, ending with a
count of 0, then 0 or 2 bytes of padding to a multiple of 4. A
command:

| Size | Type | Field | Meaning |
|---|---|---|---|
| 2 | int16 | `count` | Above 0: a strip of `count` corners, each new corner making a triangle with the two before. Below 0: a fan of −`count` corners, each new corner making a triangle with the one before and the first. 0: the end of the mesh. |
| 8 each | corner[] | `corners` | The command's corners. |

A corner:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 2 | int16 | `vertex` | The model's vertex, counting from 0. |
| 2 | 2 | int16 | `normal` | The model's normal, counting from 0. |
| 4 | 2 | int16 | `s` | Pixels from the texture's left edge. |
| 6 | 2 | int16 | `t` | Pixels from the texture's top edge. |

## Textures

`texture_count` textures of 80 bytes, from `texture_offset`. A texture:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 64 | char[64] | `name` | The texture's name, such as `DM_Base.bmp`. |
| 64 | 4 | int32 | `flags` | See "Texture flags". |
| 68 | 4 | int32 | `width` | Its width in pixels. |
| 72 | 4 | int32 | `height` | Its height in pixels. |
| 76 | 4 | int32 | `offset` | Where its picture starts. |

## Skins

`skin_family_count` × `skin_reference_count` int16 from `skin_offset`,
in rows, then 0 or 2 bytes of padding to a multiple of 4. Each row is a
skin; the number in row S, column R is the texture that a mesh whose
`skin_reference` is R shows in skin S.

## Pictures and colours

Each texture's picture is `width` × `height` bytes from its `offset`,
one byte a pixel, in rows from the top, each row from the left (inferred).
A pixel is a position in the texture's colours: 768 bytes straight
after the picture, 256 colours of three bytes each, red, green and
blue. The textures' pictures and colours follow each other with no gaps,
then 0 to 3 bytes of padding to a multiple of 4 end the file.

## Sequence group files

A sequence group file starts with this header:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | char[4] | `magic` | `IDSQ`, with no zero. |
| 4 | 4 | int32 | `version` | 10. |
| 8 | 64 | char[64] | `name` | The same path as the group's `name` in the model file. |
| 72 | 4 | int32 | `length` | The file's length in bytes. |

The animations of the group's sequences follow from offset 76, laid out
as in the model file (see "Animations"); a sequence's
`animation_offset` counts from the start of this file.

## Values

### Model flags

| Bit | Value | Meaning | Confidence |
|---|---|---|---|
| 0 | `0x1` | A trail of fire and smoke, like a rocket's. | Unconfirmed |
| 1 | `0x2` | A trail of smoke, like a grenade's. | Unconfirmed |
| 2 | `0x4` | A trail of blood. | Unconfirmed |
| 3 | `0x8` | The model turns slowly, like an item to pick up. | Unconfirmed |
| 4 | `0x10` | A green trail, split two ways. | Unconfirmed |
| 5 | `0x20` | A small trail of blood. | Unconfirmed |
| 6 | `0x40` | An orange trail, split two ways. | Unconfirmed |
| 7 | `0x80` | A purple trail. | Unconfirmed |
| 8 | `0x100` | The model is lit evenly, without shading. | Unconfirmed |
| 9 | `0x200` | The game traces against the hit boxes rather than the box. | Unconfirmed |
| 10 | `0x400` | The model takes its light from the sky. | Unconfirmed |

### Texture flags

| Bit | Value | Meaning | Confidence |
|---|---|---|---|
| 0 | `0x1` | Lit flat, without shading. | Unconfirmed |
| 1 | `0x2` | Chrome: the picture reflects, mapped from the normals. | Unconfirmed |
| 2 | `0x4` | Drawn at full brightness. | Unconfirmed |
| 3 | `0x8` | Mipmaps are turned off. | Unconfirmed |
| 4 | `0x10` | The picture has alpha. | Unconfirmed |
| 5 | `0x20` | Added to what is behind it. | Unconfirmed |
| 6 | `0x40` | Pixels of colour 255 are not drawn. | Unconfirmed |

### Motion types

| Value | Name | Meaning | Confidence |
|---|---|---|---|
| `0x1` | X | Position on x. | Confirmed |
| `0x2` | Y | Position on y. | Confirmed |
| `0x4` | Z | Position on z. | Confirmed |
| `0x8` | XR | Rotation about x. | Confirmed |
| `0x10` | YR | Rotation about y. | Confirmed |
| `0x20` | ZR | Rotation about z. | Confirmed |
| `0x40` | LX | Movement on x taken out of the animation into `linear_movement`. | Unconfirmed |
| `0x80` | LY | The same on y. | Unconfirmed |
| `0x100` | LZ | The same on z. | Unconfirmed |
| `0x200` to `0x4000` | AX, AY, AZ, AXR, AYR, AZR | Unknown. | Unknown |
| `0x8000` | RLOOP | On a bone controller: its range wraps round a whole turn. | Unconfirmed |

A bone controller's `type` is one of X to ZR, with or without RLOOP. A
blend's type is one of X to ZR. A sequence's `motion_type` is any of X
to LZ together.

### Sequence flags

| Bit | Value | Meaning | Confidence |
|---|---|---|---|
| 0 | `0x1` | The sequence loops. | Unconfirmed |

## Versions

| Version | Written by | What differs | Confidence |
|---|---|---|---|
| 10 | Valve's `studiomdl`, for every Half-Life game | The layout in this document. | Confirmed |
