# The MAP format

Quake and Half-Life map editors save maps as `.map` files, in plain
text. This is a reference to the format as Half-Life tools use it,
with both forms of texture alignment: the standard form and the Valve
220 form.

## Conventions

- The text is bytes, in the Windows code page the map was saved under
  (inferred). It holds no zero byte.
- A line ends with a line feed, or a carriage return and a line feed.
  The last line may have no line end.
- A gap is one or more spaces, tabs or carriage returns. Gaps separate
  words, and may start or end a line.
- A blank line holds nothing but gaps.
- `//` outside a setting starts a comment, which runs to the end of the
  line. A line holding only a comment is blank. A setting's line holds
  no comment.
- A number is written as C's `strtod` reads it: an optional sign,
  digits with an optional decimal point, and an optional exponent
  (`6.12303e-017`). Coordinates may be fractional (`256.969727`).
- In the tables, a word in code style (`{`) is written as shown. Other
  words name what goes there.

### Confidence

- **Confirmed:** verified.
- **Inferred:** fits everything known, but not verified.
- **Unconfirmed:** reported, but not verified.
- **Unknown:** the part's place is known, its meaning is not.

A fact with no mark is confirmed.

## Structure

Each brace, setting and face takes one line of its own. The only other
thing a brace's line may hold is a comment (`{ //brush 0`).

```
file
└── entity
    ├── setting
    └── brush
        └── face
```

The first entity is `worldspawn`, which holds the world's brushes.

## Entities

| Line | Meaning |
|---|---|
| `{` | Opens an entity. |
| settings and brushes | In any order, settings usually first. |
| `}` | Closes the entity. |

An entity with brushes is a brush entity. An entity with none is a
point entity, whose place is its `origin` setting.

## Settings

A setting is one line:

| Word | Meaning |
|---|---|
| `"` key `"` | The key: any characters but a quote mark and a line end. |
| gap | Optional. |
| `"` value `"` | The value: any characters but a quote mark. |

- There are no escapes. A backslash is an ordinary character
  (`"wad" "\half-life\valve\halflife.wad"`).
- A value may hold line ends, so a setting may run over more than one
  line. The closing quote mark is then followed by nothing but gaps on
  its line.
- Text after the value's closing quote mark has no meaning.
- A key may appear more than once in an entity.
- Settings may come after some of an entity's brushes.

## Brushes

| Line | Meaning |
|---|---|
| `{` | Opens a brush. |
| faces | One line each. |
| `}` | Closes the brush. |

A brush is the solid that lies behind all of its faces' planes.

## Faces

A face is one line:

| Words | Meaning |
|---|---|
| `(` x y z `)` | The first point on the face's plane. |
| `(` x y z `)` | The second point. |
| `(` x y z `)` | The third point. |
| texture | The texture name: one word with no gaps. |
| alignment | Every word after the texture name (see "Alignment"). |

- The three points are clockwise seen from outside the brush, so the
  plane's normal, pointing out of the brush, is (p1 − p2) × (p3 − p2)
  for points p1, p2 and p3. The points need not be corners of the
  face.
- A coordinate is a number, and may be fractional.

### Alignment

The words after the texture name take one of two forms. The form is a
property of each face, not of the file.

The standard form, five numbers:

| Words | Meaning |
|---|---|
| s offset | The offset along s, in texels. |
| t offset | The offset along t, in texels. |
| rotation | The rotation, in degrees. |
| s scale | World units per texel along s. |
| t scale | World units per texel along t. |

The Valve 220 form, fifteen words:

| Words | Meaning |
|---|---|
| `[` x y z offset `]` | The s axis, and the offset along s in texels. |
| `[` x y z offset `]` | The t axis, and the offset along t in texels. |
| rotation | The rotation, in degrees; already applied to the axes. |
| s scale | World units per texel along s. |
| t scale | World units per texel along t. |

In place of an alignment number, some faces hold `1.#INF00` or
`1.#QNAN`. These are not numbers in the sense of "Conventions". They
stand for infinity and NaN (inferred).

Any other words are not an alignment either form can read. Quake 2
maps add three numbers after the standard form: contents, surface
flags and value (unconfirmed).

A scale may be negative, which turns the texture over, or 0.

### Texture coordinates

For a point p on a face, with s axis S, t axis T, offsets and scales
as in the alignment, the texel is:

- s = (p · S) / s scale + s offset
- t = (p · T) / t scale + t offset

In the standard form, the axes follow from the plane's normal n and
the rotation r:

1. The largest of n's three numbers, sign aside, picks the axes. Where
   two are equally large, z wins, then x; y is taken only when it is
   larger than both.

   | Largest | S | T |
   |---|---|---|
   | z | +x | −y |
   | x | +y | −z |
   | y | +x | −z |

2. The rotation turns both axes in the plane of those two world axes.
   For an axis with part a along S's world axis and part b along T's,
   the turned axis has a cos r − b sin r and a sin r + b cos r there.

## Values

### Settings with a meaning to the format

| Key | Meaning | Confidence |
|---|---|---|
| `classname` | The entity's class. `worldspawn` for the first entity. | Confirmed |
| `origin` | A point entity's place: three numbers, x y z. | Confirmed |
| `mapversion` | In `worldspawn`. `220` in files written with the Valve 220 form; other values also occur. Faces in the Valve 220 form also appear in files without it. | Confirmed |
| `wad` | In `worldspawn`. The texture archives, separated by `;`. | Confirmed |

## Versions

The format has no version number. Files differ only in the form of
their faces' alignment (see "Alignment"); the rest is the same.
