# The FGD format

An FGD (Forge Game Data) file defines the entity classes a map editor
offers for a game, in plain text. This is a reference to the format as
Worldcraft, Hammer 3.x, J.A.C.K. and TrenchBroom read it for
Half-Life. The Source engine's additions are not described. Nor is
TrenchBroom's `model()` class property, whose argument is an
expression language of its own, with maps, conditions and arithmetic,
and much more complex than the rest of the format.

## Conventions

- The text is bytes, in the Windows code page the file was saved under
  (inferred).
- Lines end with a line feed, or a carriage return and a line feed.
- A gap is one or more spaces, tabs or line ends. Gaps separate words,
  and may appear between any two words: a class or a property may run
  over several lines.
- `//` outside a string starts a comment, which runs to the end of the
  line.
- A string is a double quote mark, any characters but a quote mark,
  and a closing quote mark. A string where the closing quote mark was
  left off ends at the end of its line (inferred).
- A backslash before a quote mark makes the quote mark part of the
  string (unconfirmed).
- Two strings joined by `+` are one string: `"a" + "b"` is `"ab"`
  (unconfirmed).
- A name is letters, digits and underscores.
- A number in an FGD file is an optional minus sign, then digits with
  an optional decimal point among or before them: `16`, `-0.7`, `.65`.
  It has no exponent and no plus sign.
- Keywords (class kinds, class properties and property types) are not
  case-sensitive: `flags` and `Flags` are the same.
- In the tables, a word in code style (`=`) is written as shown. Other
  words name what goes there. Parts in square brackets in a Words cell
  are optional; a literal bracket is in code style (`[`).

### Confidence

- **Confirmed:** verified.
- **Inferred:** fits everything known, but not verified.
- **Unconfirmed:** reported, but not verified.
- **Unknown:** the part's place is known, its meaning is not.

A fact with no mark is confirmed.

## Structure

A file is a list of classes and directives, in any order.

```
file
├── @include
├── @mapsize
├── @Main
└── class
    ├── class properties
    └── properties
        ├── choices
        └── flags
```

## Directives

| Words | Meaning |
|---|---|
| `@include` string | Reads the named FGD file, relative to this file's folder, as if its classes were here. A file that includes itself, directly or through others, is an error. Read by TrenchBroom, and by J.A.C.K. (inferred); not read by Worldcraft or Hammer 3.x (unconfirmed). |
| `@mapsize` `(` number `,` number `)` | The lowest and highest coordinate the game's world allows. Read by J.A.C.K. (inferred). |
| `@Main` `=` `[` settings `]` | Worldcraft: settings for the game, as `Name: "Quake"`, `Palette: "wc.pal"` and `DefaultClass: "func_door"` (inferred). TrenchBroom skips it. |

## Classes

A class:

| Words | Meaning |
|---|---|
| `@` kind | The class kind: `BaseClass`, `PointClass` or `SolidClass` (see "Class kinds"). |
| [class properties] | Any number, in any order (see "Class properties"). |
| `=` | |
| name | The class name, such as `light` or `func_door`. For a base class, the name other classes give in `base()`. |
| [`:` string] | The description shown in the editor. |
| [`:` string] | J.A.C.K.: a help text, often a URL. |
| `[` | Opens the properties. |
| [properties] | Any number (see "Properties"). |
| `]` | Closes the properties. |

A class property is a keyword followed by its arguments in brackets:

| Words | Meaning |
|---|---|
| keyword | The class property, such as `size`. |
| `(` arguments `)` | Its arguments, as each class property defines them. Some take none: `()`. |

## Properties

Each property defines a key of the entity. A property:

| Words | Meaning |
|---|---|
| name | The key, such as `targetname`. |
| `(` type `)` | The property type (see "Property types"). |
| [`:` string] | The caption shown in the editor. It may be left empty when a default or help text follows (`: : : "Help"`). |
| [`:` default] | The default value: a string or a number. It may be left empty when a help text follows (`: "Caption" : : "Help"`). |
| [`:` string] | A help text. |

A `flags` property has no caption, default or help text. A `choices`
or `flags` property is followed by its list:

| Words | Meaning |
|---|---|
| `=` | |
| `[` | Opens the list. |
| entries | Any number (see "Choices" and "Flags"). |
| `]` | Closes the list. |

### Choices

A choice:

| Words | Meaning |
|---|---|
| value | The value the key is set to: a whole number, a number with a decimal point, or a string. |
| `:` string | The caption shown in the editor. |
| [`:` string] | J.A.C.K.: a help text. |

### Flags

A flag:

| Words | Meaning |
|---|---|
| bit | The flag's value: a whole number, a power of two such as `1`, `2` or `2048`. |
| `:` string | The caption shown in the editor. |
| [`:` number] | Not 0 if the flag is set by default; 0 if not. |
| [`:` string] | J.A.C.K.: a help text. |

## Values

### Class kinds

| Kind | Meaning |
|---|---|
| `BaseClass` | Holds class properties and properties for other classes to take with `base()`. Never placed in a map. |
| `PointClass` | An entity placed at a point, with an `origin`. |
| `SolidClass` | An entity made of brushes. `worldspawn` is one. A solid class has no `size`, `studio`, `sprite`, `iconsprite` or `decal`. |

### Class properties

| Class property | Arguments | Meaning | Confidence |
|---|---|---|---|
| `base` | names, separated by `,` | The base classes whose class properties and properties this class takes. | Confirmed |
| `size` | `x y z, x y z` | The lowest and highest corners of the entity's box, from its origin. | Confirmed |
| `size` | `x y z` | The box's width, depth and height, centred on the origin: corners at half of each, either side. | Confirmed |
| `color` | `r g b` | The box's colour, each 0 to 255. Without it, the box is magenta (unconfirmed). | Confirmed |
| `iconsprite` | string | The sprite drawn in place of the box. | Confirmed |
| `sprite` | nothing | Draws the sprite named by the entity's `model` key, at the size of its `scale` key. | Confirmed |
| `sprite` | string | Draws the sprite given. | Confirmed |
| `studio` | string | Draws the model given in place of the box. | Confirmed |
| `studio` | nothing | Draws the model named by the entity's `model` key. | Inferred |
| `decal` | nothing | Draws the decal named by the entity's `texture` key. | Confirmed |
| `flags` | names, separated by `,` | Editor behaviours: `Angle` (has an angle to edit), `Light` (a light), `Path` (a path entity). `EccentricFix` also occurs. | Unconfirmed |
| `offset` | `x y z` | Moves the drawn model or box from the origin. | Unconfirmed |
| `body` | number | The body of the model to draw. | Inferred |
| `sequence` | number | The sequence of the model to draw. | Inferred |
| `skin` | number | The skin of the model to draw. | Inferred |
| `bobparms` | `x y z` | Unknown. | Unknown |

### Property types

Every value an entity's key holds in a map is a string. A property's
type says what that string holds, and so how the editor offers it for
editing; the editor stores the string as typed, and the game reads it.
In the table, parts are separated by single spaces.

Half-Life's game code reads numbers from these strings with C's
`atof` and `atoi`, in the "C" locale:

- `atof` reads an optional sign, digits with an optional decimal
  point, and an optional exponent (`1.5e2`), into a double. The game
  usually keeps the result in a 32-bit IEEE 754 float, so it is
  rounded to single precision (inferred).
- `atoi` reads an optional sign and digits, into a 32-bit int.
- Both skip spaces at the start and stop at the first character that
  doesn't fit. Text that starts with no number reads as 0. Nothing is
  refused.
- Several numbers in one string (vectors, colours) are split at
  spaces, and each part is read on its own. Missing parts read as 0.
- A game or mod may read a key its own way, and may read a key of
  type `integer` with `atof`.

| Type | The string holds | Meaning | Confidence |
|---|---|---|---|
| `string` | Any text. | Text. | Confirmed |
| `integer` | A whole number, as `atoi` reads it: `10`, `-1`. | A whole number. | Confirmed |
| `float` | A number, as `atof` reads it: `0.5`, `-12`, `1e3`. | A number with a fraction, kept as a 32-bit IEEE 754 float (inferred). | Confirmed |
| `choices` | One of the values in the property's list, as written there: `0`, `-0.7`, `sprites/glow.spr`. | The choice whose value it is. | Confirmed |
| `flags` | A whole number: the sum of the bits of the flags that are set, such as `5` for flags `1` and `4`. Used for `spawnflags` only. | The flags that are set. | Confirmed |
| `color255` | Three or four whole numbers, each 0 to 255: `255 128 0` or `255 128 0 200`. | Red, green and blue, and for a light, its brightness. | Confirmed |
| `color1` | Three numbers, each 0 to 1: `1 0.5 0`. | Red, green and blue. | Confirmed |
| `studio` | Text: a path from the game's folder, with `/` between its parts: `models/barney.mdl`. | A model file; sometimes a sprite file. | Confirmed |
| `sprite` | Text: a path, as for `studio`: `sprites/glow01.spr`. | A sprite file. | Confirmed |
| `sound` | Text: a path from the game's `sound` folder: `ambience/drips.wav`. | A sound file. | Inferred |
| `decal` | Text: a name: `{BIGBLOOD1`. | A decal. | Inferred |
| `sky` | Text: a name: `desert`. | A sky. | Inferred |
| `target_source` | Text: a name, chosen by the mapper: `door1`. | This entity's name. Other entities target it by giving this name in a `target_destination` key. | Confirmed |
| `target_destination` | Text: a name: `door1`. | The name of the entity this one targets: the value of that entity's `target_source` key. | Confirmed |
| `target_generic` | Text: a name. | The name of an entity. | Unconfirmed |
| `vector` | Three numbers: `0 0 64`. | An offset: x, y, z. | Unconfirmed |
| `angle` | Three numbers: `0 90 0`. | Angles: pitch, yaw, roll. | Unconfirmed |
| `scale` | A number: `1.5`. | A scale. | Unconfirmed |
| `texture` | Text: a name. | A texture. | Unconfirmed |
| `script` | Text. | Unknown. | Unknown |

## Versions

The format has no version number. J.A.C.K. adds an optional help text
to classes, choices and flags (see "Classes", "Choices" and "Flags").
Worldcraft and Hammer 3.x may refuse files that use it (unconfirmed).
