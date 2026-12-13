# The pointfile format

The format of the `.pts` file that the map compilers of Quake and
Half-Life write when a map leaks: the way from an entity to the void
outside the map, as a list of points. This covers Quake's qbsp, Valve's
qbsp2, ZHLT, VHLT, SDHLT, PrimeXT and ericw-tools, in the versions that
"Versions" names.

## Conventions

- The file is plain ASCII text, one point to a line.
- A line ends with a line feed, or with a carriage return and a line
  feed (see "Versions"). The last line ends so too.
- There is nothing else in the file: no header, no count, no blank
  lines and nothing after the last line.
- The file may be empty.
- A number takes one of two forms (see "Versions"):
  - **Fixed:** as C's `printf` writes `%f`: a minus sign when it is
    below zero, the whole part in decimal digits, a full stop, and six
    decimal digits, such as `-12.500000` or `3.000000`.
  - **Shortest:** a minus sign when it is below zero, the whole part,
    and, when the number is not whole, a full stop and as many decimal
    digits as tell it from every other 64-bit float (inferred), such
    as `-48` or `-218.4255457731511`. A number very near zero has one
    digit before the full stop and then `e`, a minus sign and two
    digits of exponent, such as `5.950795411990839e-13`.

### Confidence

- **Confirmed:** verified.
- **Inferred:** fits everything known, but not verified.
- **Unconfirmed:** reported, but not verified.
- **Unknown:** the field's size and place are known, its meaning is
  not.

A fact with no mark is confirmed.

## Structure

```
pointfile
└── point line    (any number, in order along the way)
```

## Point line

| Words | Meaning |
|---|---|
| x | The point's x coordinate, in map units, as a number such as `-1024.000000`. |
| y | Its y coordinate. |
| z | Its z coordinate. |

The three numbers are separated by one space each.

The way is a row of positions joined by straight stretches, from the
entity out to the void. A position is the middle of an opening between
two parts of the map; in some versions the first is the entity's
origin. The file holds each stretch's points, stretch after stretch
along the way.

## Values

### How a stretch's points are laid out

| Layout | Points |
|---|---|
| Stepped | One at the stretch's start and then one every 2 units towards its end, for as long as more than 2 units are left. The last is more than 2 and at most 4 units from the end, which has no point. A stretch of 2 units or less has none. |
| Stepped, start twice | As stepped, after one more point at the stretch's start. A stretch of 2 units or less has that one point. |
| Ends | Two: the stretch's start and its end. |

### Which way a stretch runs

| Stretch | Meaning |
|---|---|
| Forward | A stretch starts at the position nearer the entity and ends at the next. Each starts where the one before ended. |
| Backward | A stretch starts at the position nearer the void and ends at the one before it. Each ends where the one before started, so the file's points step back along a stretch and jump forward to the next. |

## Versions

| Compiler | Numbers | Line end on Windows | Stretch | Layout |
|---|---|---|---|---|
| Valve's qbsp2 (Half-Life SDK) | Fixed | Carriage return and line feed | Backward | Stepped |
| ZHLT 3.4 hlbsp | Fixed | Line feed | Backward | Stepped, start twice |
| VHLT v34 hlbsp | Fixed | Line feed | Forward | Stepped, start twice |
| SDHLT 1.3.1 sdHLBSP | Fixed | Carriage return and line feed | Forward | Stepped, start twice |
| PrimeXT pxbsp | Fixed | Carriage return and line feed | Forward | Stepped, start twice |
| ericw-tools 0.18.1 qbsp | Fixed | Carriage return and line feed | Forward | Stepped |
| ericw-tools 2.0.0-alpha11 qbsp | Shortest | Carriage return and line feed | Forward | Ends |
| Quake's qbsp | Fixed | Carriage return and line feed | Backward | Stepped |

- Quake's qbsp, as id Software released it, writes a file with no
  points, for a map that leaks and for one that does not. Its row
  gives what it writes when the count of stretches to write, which the
  source never sets, is set.
- On Linux, SDHLT ends a line with a line feed.
- In ericw-tools, the way's first position is the origin of the entity.
- In ericw-tools 0.18.1, a few of a stretch's last points are up to
  4.6 units from the next stretch's first.
- In Valve's qbsp2, the first stretch ends at a position that no other
  stretch starts at.
- That the way runs from the entity out to the void is inferred for
  Quake's qbsp, Valve's qbsp2 and ZHLT.
