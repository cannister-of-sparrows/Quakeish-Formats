# The Half-Life BSP format

Half-Life and the games built on it load compiled maps from `.bsp`
files. This is a byte-level reference to version 30 of the format.

## Conventions

- Every number is little-endian.
- Fields follow each other with no padding between them.
- Offsets are in bytes. A lump's place counts from the start of the
  file; a texture's offsets count from the start of the textures lump,
  or of the texture.
- A run of records is a first index and a count, both into the same
  lump.
- Floats may hold any bits.

| Type | Size | Meaning |
|---|---|---|
| byte | 1 | An unsigned 8-bit number. |
| int16 | 2 | A signed 16-bit number, two's complement. |
| uint16 | 2 | An unsigned 16-bit number. |
| int32 | 4 | A signed 32-bit number, two's complement. |
| uint32 | 4 | An unsigned 32-bit number. |
| float | 4 | An IEEE 754 single-precision number. |
| vector | 12 | Three floats: x, y, z. |
| char[n] | n | n bytes holding a name, ended by a zero. |

### Confidence

- **Confirmed:** verified.
- **Inferred:** fits everything known, but not verified.
- **Unconfirmed:** reported, but not verified.
- **Unknown:** the field's size and place are known, its meaning is
  not.

A fact with no mark is confirmed.

## Structure

The header gives the place and length of 15 lumps. Each lump holds one
kind of data.

```
file
├── header
└── lumps
    ├──  0 entities
    ├──  1 planes
    ├──  2 textures
    ├──  3 vertices
    ├──  4 visibility
    ├──  5 nodes ........... the drawing tree
    ├──  6 texinfo
    ├──  7 faces
    ├──  8 lighting
    ├──  9 clipnodes ....... the collision trees
    ├── 10 leaves
    ├── 11 marksurfaces
    ├── 12 edges
    ├── 13 surfedges
    └── 14 models
```

How the records refer to each other:

```
model ── headnodes ──> node ── children ──> node or leaf
  │                     │                     └── marksurfaces ──> face
  │                     └── plane, faces
  ├── clipnode roots ──> clipnode ── children ──> clipnode or contents
  └── faces ──> face ── plane, texinfo, lighting
                 └── surfedges ──> edge ──> vertex

texinfo ──> texture        leaf ──> visibility row
```

## Header

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | int32 | `version` | 30. |
| 4 | 120 | lump[15] | `lumps` | The lumps, in the order of "Structure". |

A lump:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | int32 | `place` | Where the lump starts. |
| 4 | 4 | int32 | `length` | The lump's length in bytes. For a lump of records, a whole number of records. |

Every lump starts at a multiple of 4 bytes. The lumps may lie in any
order after the header; between one lump and the next are 0 to 3
bytes of padding, usually zeros. The last lump ends the file.

## Entities (lump 0)

The entities as text, in the syntax of a `.map` file's entities
without brushes (see `docs/map-format.md`):

```
{
"classname" "worldspawn"
"wad" "\half-life\valve\halflife.wad"
}
{
"model" "*1"
"classname" "func_door"
}
```

- A brush entity's `model` key is `*` and the number of its model in
  the models lump: `*1`.
- The world is the first entity, `worldspawn`, and uses model 0.
- Lines end with a line feed, or a carriage return and a line feed.
- The text usually starts with `{`. A few files have a tab or other
  white space before it, which the game skips (inferred).
- The text usually ends with a zero byte, which the lump's length
  counts. A few files have more bytes after it, such as a line end, a
  space or a second zero; a few have no zero at all, and end with a
  line end and a space. The game reads only up to the first zero, or to
  the lump's end (inferred).

## Planes (lump 1)

A plane, 20 bytes:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 12 | vector | `normal` | The plane's normal, of length 1. |
| 12 | 4 | float | `distance` | The plane holds the points p where normal · p = distance. |
| 16 | 4 | int32 | `type` | Which axis the normal lies along or nearest (see "Plane types"). |

## Textures (lump 2)

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | int32 | `texture_count` | How many textures there are. |
| 4 | 4 each | int32 | `texture_place` | For each texture, where its record starts in this lump, or −1 for a texture with no record. |

Then the texture records. A texture record has the layout of a WAD3
texture (see `docs/wad3-format.md`, "Textures"):

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 16 | char[16] | `name` | The texture's name. |
| 16 | 4 | uint32 | `width` | Width in pixels. |
| 20 | 4 | uint32 | `height` | Height in pixels. |
| 24 | 16 | uint32[4] | `offsets` | Where each of the four pictures starts, from the start of the record. All four are 0 when the texture's pictures are in a WAD file instead, named by the `wad` key of `worldspawn`. |

When the offsets are not 0, the four pictures and the colours follow,
as in a WAD3 texture.

- The records follow the places straight away, one after another.
- In a stored texture, the pictures are packed from offset 40, and
  the colours hold 256 colours and 2 bytes of padding, as in a WAD3
  file.
- A name has whatever the compiler's memory held after its zero.

## Vertices (lump 3)

A vertex, 12 bytes:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 12 | vector | `point` | The vertex. |

## Visibility (lump 4)

The visibility lump holds one row for each leaf that has one, run-length
compressed. A leaf's `visibility_place` says where its row starts.

A row, once decompressed, is (`visible_leaves` + 7) / 8 bytes long,
where `visible_leaves` is that of model 0, rounded down. Bit i of the
row (byte i / 8, the bit worth 2^(i mod 8)) is 1 when leaf i + 1 may be
seen from the row's leaf. Leaf 0 has no bit.

Compression: the compressed row is a run of bytes, read until the
decompressed row is full:

| Byte | Meaning |
|---|---|
| Not 0 | Itself. |
| 0, then n | n bytes of 0. |

A zero run may give more zero bytes than the row has left; the row
still ends at its length. Leaves past model 0's `visible_leaves` have
no row.

## Nodes (lump 5)

The nodes form the drawing tree: hull 0 of each model. A node, 24
bytes:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | int32 | `plane` | The plane that splits the node. |
| 4 | 4 | int16[2] | `children` | The child in front of the plane, then the one behind. A child of 0 or more is a node; a child c below 0 is leaf −(c + 1). |
| 8 | 6 | int16[3] | `mins` | The lowest corner of a box around the node, in whole units. |
| 14 | 6 | int16[3] | `maxs` | The highest corner. |
| 20 | 2 | uint16 | `first_face` | The faces that lie on the node's plane: a run of the faces lump. |
| 22 | 2 | uint16 | `face_count` | |

## Texinfo (lump 6)

A texinfo says how a texture lies on faces. A texinfo, 40 bytes:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 16 | float[4] | `s` | The s axis x, y, z, and the s offset. |
| 16 | 16 | float[4] | `t` | The t axis x, y, z, and the t offset. |
| 32 | 4 | int32 | `texture` | The texture, by its number in the textures lump. |
| 36 | 4 | int32 | `flags` | 1 for a texture drawn without a light-map, such as sky; otherwise 0. |

A point p on a face has texture coordinates, in texels:

- s = p · (s x, s y, s z) + s offset
- t = p · (t x, t y, t z) + t offset

## Faces (lump 7)

A face is a convex polygon. A face, 20 bytes:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 2 | uint16 | `plane` | The plane the face lies on. |
| 2 | 2 | int16 | `side` | 0 when the face looks the way of its plane's normal, 1 when it looks the other way. |
| 4 | 4 | int32 | `first_edge` | The face's edges: a run of the surfedges lump. |
| 8 | 2 | int16 | `edge_count` | How many edges, and so corners, the face has; at least 3. |
| 10 | 2 | int16 | `texinfo` | The face's texinfo. |
| 12 | 4 | byte[4] | `styles` | The light style of each of the face's light-maps, or 255 for none (see "Light styles"). |
| 16 | 4 | int32 | `light_place` | Where the face's light-maps start in the lighting lump, or −1 for none. |

The face's corners, in order: for each of its surfedges, the vertex the
edge starts from.

## Lighting (lump 8)

The light-maps of the faces, three bytes a sample: red, green, blue.

A face's light-maps start at its `light_place`. It has one light-map
for each of its styles before the first 255, one after another; a
face whose first style is 255 has none, even when its `light_place`
is not −1. When the lighting lump is empty, no face has light-maps,
whatever its `light_place` and styles say. Each
light-map is a grid of samples, in rows along t, each row along s.

The size of the grid comes from the texture coordinates of the face's
corners (see "Texinfo"):

1. For each corner, work out s and t in double precision, the offset
   included, then round each to a float.
2. Take the lowest and highest s, and the lowest and highest t.
3. Divide each by 16. Round the lowest down and the highest up, to
   whole numbers: smin, smax, tmin, tmax.
4. The grid has smax − smin + 1 samples along s and tmax − tmin + 1
   along t.

Sample (i, j) of the grid lies at s = (smin + i) × 16 and
t = (tmin + j) × 16. A face whose texinfo has flag 1 has no light-map.
On a face with a light-map, smax − smin and tmax − tmin are at most
16, except in a few maps that hold faces of 17.

The light-maps of the faces usually fill the lump with no gaps. Some
files have bytes in the lump that no face uses.

## Clipnodes (lump 9)

The clipnodes form the collision trees: hulls 1, 2 and 3 of each model.
A clipnode, 8 bytes:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | int32 | `plane` | The plane that splits the clipnode. |
| 4 | 4 | int16[2] | `children` | The child in front of the plane, then the one behind. A child of 0 or more is a clipnode; a child below 0 is the contents there (see "Contents"). |

## Leaves (lump 10)

A leaf is a convex part of space with one kind of contents. A leaf, 28
bytes:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | int32 | `contents` | What fills the leaf (see "Contents"). |
| 4 | 4 | int32 | `visibility_place` | Where the leaf's visibility row starts in the visibility lump, or −1 for none. |
| 8 | 6 | int16[3] | `mins` | The lowest corner of a box around the leaf, in whole units. |
| 14 | 6 | int16[3] | `maxs` | The highest corner. |
| 20 | 2 | uint16 | `first_marksurface` | The faces seen in the leaf: a run of the marksurfaces lump. |
| 22 | 2 | uint16 | `marksurface_count` | |
| 24 | 4 | byte[4] | `ambient` | How loud the water, sky, slime and lava sounds are in the leaf, 0 to 255 (unconfirmed). |

Leaf 0 is the solid leaf every model's tree shares: its contents are
−2, it has no visibility row, and its `visibility_place` is 0 or −1.

## Marksurfaces (lump 11)

A marksurface, 2 bytes:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 2 | uint16 | `face` | A face, by its number in the faces lump. |

## Edges (lump 12)

An edge, 4 bytes:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | uint16[2] | `vertices` | The vertices the edge runs from and to. |

Edge 0 is never used by a face, because surfedge 0 can't say which way
it runs.

## Surfedges (lump 13)

A surfedge, 4 bytes:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 4 | int32 | `edge` | An edge e greater than 0 walked as stored; −e, the same edge walked from its second vertex to its first. |

## Models (lump 14)

Model 0 is the world; each other model is a brush entity. A model, 64
bytes:

| Offset | Size | Type | Field | Meaning |
|---|---|---|---|---|
| 0 | 12 | vector | `mins` | The lowest corner of a box around the model. |
| 12 | 12 | vector | `maxs` | The highest corner. |
| 24 | 12 | vector | `origin` | The model's origin. |
| 36 | 16 | int32[4] | `headnodes` | The root of each hull's tree. Hull 0's is a node; hulls 1 to 3's are clipnodes. A root below 0 is, for hull 0, leaf −(root + 1), and for the others the contents of the whole hull. On some small brush entities, the roots of hulls 1 to 3 are all the clipnode count, one past the last clipnode: the model has no collision tree for those hulls (inferred). |
| 52 | 4 | int32 | `visible_leaves` | How many leaves, after leaf 0, have visibility rows. For model 0, leaves 1 to `visible_leaves` have rows. For other models, the number of leaves in the model's tree that are not solid, or 0 (inferred). |
| 56 | 4 | int32 | `first_face` | The model's faces: a run of the faces lump. |
| 60 | 4 | int32 | `face_count` | |

The hulls are the shapes the collision trees are built for:

| Hull | For | Tree |
|---|---|---|
| 0 | A point | Nodes |
| 1 | A standing player, 32 × 32 × 72 | Clipnodes |
| 2 | A large monster, 64 × 64 × 64 | Clipnodes |
| 3 | A crouching player, 32 × 32 × 36 | Clipnodes |

The sizes are the compiler's defaults; a game may build its hulls for
other sizes (unconfirmed).

## Values

### Plane types

| Type | Meaning |
|---|---|
| 0 | The normal is along x. |
| 1 | The normal is along y. |
| 2 | The normal is along z. |
| 3 | The normal is nearest to x, without lying along it. |
| 4 | The normal is nearest to y. |
| 5 | The normal is nearest to z. |

When two or three of the normal's parts are equally large, sign aside,
the type is that of one of them, or 5 whatever the tie: compilers
differ.

### Contents

| Value | Meaning | Confidence |
|---|---|---|
| −1 | Empty. | Confirmed |
| −2 | Solid. | Confirmed |
| −3 | Water. | Confirmed |
| −4 | Slime. | Confirmed |
| −5 | Lava. | Confirmed |
| −6 | Sky. | Confirmed |
| −9 | Current towards 0°. | Confirmed |
| −10 | Current towards 90°. | Confirmed |
| −11 | Current towards 180°. | Confirmed |
| −12 | Current towards 270°. | Confirmed |
| −13 | Current upwards. | Confirmed |
| −14 | Current downwards. | Confirmed |
| −15 | Translucent. | Unconfirmed |
| −16 | Ladder. | Unconfirmed |
| −17 | Unknown; occurs in Day of Defeat maps. | Unknown |

The compiler turns origin (−7) and clip (−8) into other contents, so
neither appears in a file.

### Light styles

| Style | Meaning |
|---|---|
| 0 | Normal light, always on. |
| 1 to 31 | Light that flickers or pulses, in a pattern the game gives each number (unconfirmed). |
| 32 and up | Light from a named light entity, which can be switched: the compiler gives each name its own style, from 32. |
| 255 | No light-map in this slot; every later slot is 255 too. |

### Texture names

Besides the names of "Texture names" in `docs/wad3-format.md`:

| Name | Meaning | Confidence |
|---|---|---|
| `?_rad` and digits | A texture the compiler made from a face's light-map; the digits are the number of the face's own texinfo. | Confirmed |

## Versions

Only version 30 is described. Blue Shift's maps swap the first two
lump entries of the header: entry 0 gives the planes and entry 1 the
entities. Nothing else in the file marks this. A file whose first two
lumps are both empty reads the same in either order.
