/* SPDX-License-Identifier: Unlicense

   This code is a reference implementation, provided in the hope that it
   is useful, but it may not be perfect.

   This is free and unencumbered software released into the public
   domain.

   Anyone is free to copy, modify, publish, use, compile, sell, or
   distribute this software, either in source code form or as a compiled
   binary, for any purpose, commercial or non-commercial, and by any
   means.

   In jurisdictions that recognize copyright laws, the author or authors
   of this software dedicate any and all copyright interest in the
   software to the public domain. We make this dedication for the
   benefit of the public at large and to the detriment of our heirs and
   successors. We intend this dedication to be an overt act of
   relinquishment in perpetuity of all present and future rights to this
   software under copyright law.

   THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
   EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
   MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
   NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS BE LIABLE FOR ANY
   CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
   TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
   SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

   For more information, please refer to <https://unlicense.org/> */

/* fgd_reader.h: a reference reader for Half-Life FGD (Forge Game Data)
   files.

   This header reads a whole FGD file, already in memory, into plain
   structs: the entity classes the file defines, with their class
   properties and properties, and the directives `@include`, `@mapsize`
   and `@Main`. It reads the format as Worldcraft, Hammer 3.x, J.A.C.K.
   and TrenchBroom read it for Half-Life, without the Source engine's
   additions and without TrenchBroom's `model()` expressions. It reads
   only; it has no writer, and it does not follow `@include`: it keeps
   the named path, for the caller to read.

   To use it, write

       #define FGD_READER_IMPLEMENTATION
       #include "fgd_reader.h"

   in exactly one C file. Every other file includes the header without
   the define, and gets only the declarations. Then call `fgd_read` with
   the file's text, look at the `FgdFile` it returns, and give it to
   `fgd_free` when done.

   The text is read as words:

   - A gap is one or more spaces, tabs, carriage returns or line feeds.
     Gaps separate words and may come between any two of them, so a
     class may run over many lines. A line ends with a line feed.
   - `//` outside a string starts a comment that runs to the end of the
     line.
   - A string is a quote mark, any characters but a quote mark, and a
     closing quote mark. A backslash before a quote mark makes the quote
     mark part of the string. A string with no closing quote mark ends
     at the end of its line, without the carriage return. Two strings
     joined by `+` are one string.
   - A name is letters, digits and underscores. A number is an optional
     minus sign, then digits with an optional decimal point among or
     before them, as in `16`, `-0.7` and `.65`. A word that fits both,
     such as `16`, is a number.
   - `@ ( ) , : = [ ] +` are words of their own.
   - Keywords are not case-sensitive: the class kinds, the directives,
     the class properties' keywords and the property types.

   The reader never reads past the end of the text. It refuses text
   with a zero byte, a character that is in none of these words, a word
   that is neither a name nor a number, a class kind or directive it
   does not cover, and anything that is not what its place calls for,
   with the fault and the line. A class property is kept with whatever
   names, numbers and strings its arguments hold, so a keyword the
   reader does not know is kept, not refused; so is a property type it
   does not know. A class property whose arguments hold anything else,
   as TrenchBroom's `model()` does, is refused.

   A number's value is read with C's `strtod`, in the "C" locale. Memory
   comes from `malloc` and goes back through `free`. The reader holds no
   state between calls, so separate calls may run on separate threads,
   while the locale stays "C". */

#ifndef FGD_READER_H
#define FGD_READER_H

/* What a word holds. `FGD_WORD_NONE` is a word that is not there: an
   optional part left out. `FGD_WORD_EMPTY` is a property's default
   left empty before a help text, as in `: "Caption" : : "Help"`. */
typedef enum FgdWordKind {
    FGD_WORD_NONE,
    FGD_WORD_EMPTY,
    FGD_WORD_NAME,
    FGD_WORD_NUMBER,
    FGD_WORD_STRING
} FgdWordKind;

/* A name, a number or a string. `text` is a C string: a name or a
   number as written, or a string's characters with joins and escapes
   undone. It is NULL for `FGD_WORD_NONE` and `FGD_WORD_EMPTY`.
   `number` is a number's value, and 0 for every other kind. */
typedef struct FgdWord {
    FgdWordKind kind;
    char *text;
    double number;
} FgdWord;

/* One argument of a class property: the words between two commas, or
   between a comma and a bracket. `size(-16 -16 0, 16 16 72)` has two
   arguments of three numbers each. */
typedef struct FgdArgument {
    FgdWord *words;
    long word_count;
} FgdArgument;

/* A class property, such as `size(16 16 16)`. `keyword` is as written;
   compare it without regard to case. `()` gives no arguments. `line`
   is the line the keyword is on, counting from 1. */
typedef struct FgdClassProperty {
    char *keyword;
    FgdArgument *arguments;
    long argument_count;
    unsigned long line;
} FgdClassProperty;

/* The property types the reader knows, and `FGD_TYPE_OTHER` for any
   other name. */
typedef enum FgdPropertyType {
    FGD_TYPE_STRING,
    FGD_TYPE_INTEGER,
    FGD_TYPE_FLOAT,
    FGD_TYPE_CHOICES,
    FGD_TYPE_FLAGS,
    FGD_TYPE_COLOR255,
    FGD_TYPE_COLOR1,
    FGD_TYPE_STUDIO,
    FGD_TYPE_SPRITE,
    FGD_TYPE_SOUND,
    FGD_TYPE_DECAL,
    FGD_TYPE_SKY,
    FGD_TYPE_TARGET_SOURCE,
    FGD_TYPE_TARGET_DESTINATION,
    FGD_TYPE_TARGET_GENERIC,
    FGD_TYPE_VECTOR,
    FGD_TYPE_ANGLE,
    FGD_TYPE_SCALE,
    FGD_TYPE_TEXTURE,
    FGD_TYPE_SCRIPT,
    FGD_TYPE_OTHER
} FgdPropertyType;

/* One entry of a `choices` property's list. `value` is a number or a
   string. `help` is NULL when left out. */
typedef struct FgdChoice {
    FgdWord value;
    char *caption;
    char *help;
    unsigned long line;
} FgdChoice;

/* One entry of a `flags` property's list. `bit` is a whole number,
   usually a power of two. `set_by_default` is a number, not 0 when the
   flag is set by default, or `FGD_WORD_NONE` when left out. `help` is
   NULL when left out. */
typedef struct FgdFlag {
    FgdWord bit;
    char *caption;
    FgdWord set_by_default;
    char *help;
    unsigned long line;
} FgdFlag;

/* A property: one key of the entity. `type_name` is as written, and
   `type` is what it names. `caption` is NULL when left out or left
   empty, and always for a `flags` property. `default_value` is a
   number or a string, `FGD_WORD_EMPTY`, or `FGD_WORD_NONE` when left
   out. `help` is NULL when left out. Only a `choices` property has
   choices, and only a `flags` property has flags. */
typedef struct FgdProperty {
    char *name;
    char *type_name;
    FgdPropertyType type;
    char *caption;
    FgdWord default_value;
    char *help;
    FgdChoice *choices;
    long choice_count;
    FgdFlag *flags;
    long flag_count;
    unsigned long line;
} FgdProperty;

/* The three kinds of class. */
typedef enum FgdClassKind {
    FGD_CLASS_BASE,
    FGD_CLASS_POINT,
    FGD_CLASS_SOLID
} FgdClassKind;

/* An entity class. `description` and `help` are NULL when left out.
   `line` is the line its `@` is on. */
typedef struct FgdClass {
    FgdClassKind kind;
    FgdClassProperty *class_properties;
    long class_property_count;
    char *name;
    char *description;
    char *help;
    FgdProperty *properties;
    long property_count;
    unsigned long line;
} FgdClass;

/* The three directives. */
typedef enum FgdDirectiveKind {
    FGD_DIRECTIVE_INCLUDE,
    FGD_DIRECTIVE_MAPSIZE,
    FGD_DIRECTIVE_MAIN
} FgdDirectiveKind;

/* One setting of `@Main`, such as `Name: "Quake"`. `value` is a number
   or a string. */
typedef struct FgdMainSetting {
    char *name;
    FgdWord value;
    unsigned long line;
} FgdMainSetting;

/* A directive. `path` is the file `@include` names, and NULL for the
   others. `lowest` and `highest` are the numbers of `@mapsize`, and
   `FGD_WORD_NONE` for the others. Only `@Main` has settings.
   `classes_before` is how many classes come before the directive in
   the text, which places an included file's classes. `line` is the
   line its `@` is on. */
typedef struct FgdDirective {
    FgdDirectiveKind kind;
    char *path;
    FgdWord lowest;
    FgdWord highest;
    FgdMainSetting *settings;
    long setting_count;
    long classes_before;
    unsigned long line;
} FgdDirective;

/* A whole file: its classes and its directives, each in text order. */
typedef struct FgdFile {
    FgdClass *classes;
    long class_count;
    FgdDirective *directives;
    long directive_count;
} FgdFile;

/* Why a file was refused: a sentence, and the line, counting from 1,
   where the reader found the fault. */
typedef struct FgdProblem {
    const char *fault;
    unsigned long line;
} FgdProblem;

/* Reads the `length` bytes at `text` as an FGD file. Returns the file,
   or NULL when the text is refused or memory runs out; then, when
   `problem` is not NULL, fills it in, and "out of memory" is the fault
   when memory ran out. The text need not end in a zero byte. The
   result keeps no pointer to `text`. */
FgdFile *fgd_read(const char *text, unsigned long length, FgdProblem *problem);

/* Frees a file that `fgd_read` returned, and everything in it. Does
   nothing when `file` is NULL. */
void fgd_free(FgdFile *file);

#endif /* FGD_READER_H */

#ifdef FGD_READER_IMPLEMENTATION

#include <limits.h>
#include <stdlib.h>
#include <string.h>

/* The words the text is made of. */
typedef enum FgdReaderToken {
    FGD_READER_END,
    FGD_READER_WORD,
    FGD_READER_STRING,
    FGD_READER_AT,
    FGD_READER_OPEN,
    FGD_READER_CLOSE,
    FGD_READER_COMMA,
    FGD_READER_COLON,
    FGD_READER_EQUALS,
    FGD_READER_OPEN_LIST,
    FGD_READER_CLOSE_LIST,
    FGD_READER_PLUS
} FgdReaderToken;

/* Where the reader is in the text, the word it is looking at, and the
   first fault it found. For a string, `start` and `length` are its
   characters between the quote marks, escapes still in place. */
typedef struct FgdReader {
    const char *text;
    unsigned long length;
    unsigned long offset;
    unsigned long line;
    FgdReaderToken token;
    unsigned long start;
    unsigned long token_length;
    unsigned long token_line;
    const char *fault;
    unsigned long fault_line;
} FgdReader;

/* Records why the file is refused, keeping the first fault only.
   Always returns 0, so that a caller can write `return
   fgd_reader_fail(...)`. */
static int fgd_reader_fail(FgdReader *reader, const char *fault)
{
    if (reader->fault == NULL) {
        reader->fault = fault;
        reader->fault_line = reader->token_line;
    }
    return 0;
}

static int fgd_reader_is_name_character(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
        || (c >= '0' && c <= '9') || c == '_';
}

static int fgd_reader_is_word_character(char c)
{
    return fgd_reader_is_name_character(c) || c == '-' || c == '.';
}

/* Moves to the next word, past gaps and comments. At the end of the
   text, the word is `FGD_READER_END`. Returns 0 for a character that
   starts no word. */
static int fgd_reader_advance(FgdReader *reader)
{

    const char *text = reader->text;
    unsigned long at;
    unsigned long end;

    for (;;) {
        while (reader->offset < reader->length
            && (text[reader->offset] == ' ' || text[reader->offset] == '\t'
                || text[reader->offset] == '\r'
                || text[reader->offset] == '\n')) {
            if (text[reader->offset] == '\n') {
                reader->line++;
            }
            reader->offset++;
        }
        if (reader->offset + 1 < reader->length
            && text[reader->offset] == '/' && text[reader->offset + 1] == '/') {
            while (reader->offset < reader->length
                && text[reader->offset] != '\n') {
                reader->offset++;
            }
        } else {
            break;
        }
    }
    reader->token_line = reader->line;
    reader->start = reader->offset;
    reader->token_length = 1;
    if (reader->offset == reader->length) {
        reader->token = FGD_READER_END;
        reader->token_length = 0;
        return 1;
    }
    switch (text[reader->offset]) {
    case '@': reader->token = FGD_READER_AT; break;
    case '(': reader->token = FGD_READER_OPEN; break;
    case ')': reader->token = FGD_READER_CLOSE; break;
    case ',': reader->token = FGD_READER_COMMA; break;
    case ':': reader->token = FGD_READER_COLON; break;
    case '=': reader->token = FGD_READER_EQUALS; break;
    case '[': reader->token = FGD_READER_OPEN_LIST; break;
    case ']': reader->token = FGD_READER_CLOSE_LIST; break;
    case '+': reader->token = FGD_READER_PLUS; break;
    case '"':
        at = reader->offset + 1;
        while (at < reader->length && text[at] != '\n' && text[at] != '"') {
            if (text[at] == '\\' && at + 1 < reader->length
                && text[at + 1] == '"') {
                at++;
            }
            at++;
        }
        reader->token = FGD_READER_STRING;
        reader->start = reader->offset + 1;
        if (at < reader->length && text[at] == '"') {
            reader->token_length = at - reader->start;
            reader->offset = at + 1;
        } else {
            end = at;
            if (end > reader->start && text[end - 1] == '\r') {
                end--;
            }
            reader->token_length = end - reader->start;
            reader->offset = at;
        }
        return 1;
    default:
        if (!fgd_reader_is_word_character(text[reader->offset])) {
            return fgd_reader_fail(
                reader, "a character is not part of any word of the format");
        }
        at = reader->offset;
        while (at < reader->length && fgd_reader_is_word_character(text[at])) {
            at++;
        }
        reader->token = FGD_READER_WORD;
        reader->token_length = at - reader->offset;
        reader->offset = at;
        return 1;
    }
    reader->offset++;
    return 1;
}

/* Checks that the word is `token`, refusing it with `fault` if not,
   and moves past it. */
static int fgd_reader_expect(
    FgdReader *reader, FgdReaderToken token, const char *fault)
{
    if (reader->token != token) {
        return fgd_reader_fail(reader, fault);
    }
    return fgd_reader_advance(reader);
}

/* Returns 1 when the word is a number: an optional minus sign, then
   digits with an optional decimal point among or before them. */
static int fgd_reader_word_is_number(const FgdReader *reader)
{

    const char *word = reader->text + reader->start;
    unsigned long length = reader->token_length;
    unsigned long at = 0;
    unsigned long whole = 0;
    unsigned long fraction = 0;

    if (at < length && word[at] == '-') {
        at++;
    }
    while (at < length && word[at] >= '0' && word[at] <= '9') {
        at++;
        whole++;
    }
    if (at < length && word[at] == '.') {
        at++;
        while (at < length && word[at] >= '0' && word[at] <= '9') {
            at++;
            fraction++;
        }
        if (fraction == 0) {
            return 0;
        }
    }
    return at == length && whole + fraction != 0;
}

/* Returns 1 when the word is a whole number: an optional minus sign,
   then digits. */
static int fgd_reader_word_is_whole_number(const FgdReader *reader)
{
    return fgd_reader_word_is_number(reader)
        && memchr(reader->text + reader->start, '.', reader->token_length)
            == NULL;
}

/* Returns 1 when the word is a name: letters, digits and underscores. */
static int fgd_reader_word_is_name(const FgdReader *reader)
{

    unsigned long at;

    if (reader->token != FGD_READER_WORD) {
        return 0;
    }
    for (at = 0; at < reader->token_length; at++) {
        if (!fgd_reader_is_name_character(reader->text[reader->start + at])) {
            return 0;
        }
    }
    return 1;
}

/* Returns 1 when the word is `keyword`, without regard to case. */
static int fgd_reader_word_is(const FgdReader *reader, const char *keyword)
{

    unsigned long at;
    char c;

    if (reader->token != FGD_READER_WORD
        || reader->token_length != strlen(keyword)) {
        return 0;
    }
    for (at = 0; at < reader->token_length; at++) {
        c = reader->text[reader->start + at];
        if (c >= 'A' && c <= 'Z') {
            c = (char)(c - 'A' + 'a');
        }
        if (c != keyword[at]) {
            return 0;
        }
    }
    return 1;
}

/* Copies the word as a C string into `*copy`, and moves past it. */
static int fgd_reader_take_word_text(FgdReader *reader, char **copy)
{
    *copy = (char *)malloc(reader->token_length + 1);
    if (*copy == NULL) {
        return fgd_reader_fail(reader, "out of memory");
    }
    memcpy(*copy, reader->text + reader->start, reader->token_length);
    (*copy)[reader->token_length] = '\0';
    return fgd_reader_advance(reader);
}

/* Copies a name into `*name`, refusing anything else with `fault`. */
static int fgd_reader_take_name(
    FgdReader *reader, char **name, const char *fault)
{
    if (!fgd_reader_word_is_name(reader)) {
        return fgd_reader_fail(reader, fault);
    }
    return fgd_reader_take_word_text(reader, name);
}

/* Reads a string, and any strings joined to it by `+`, into `*text`
   as a C string with the escapes undone. Refuses anything else with
   `fault`. */
static int fgd_reader_take_string(
    FgdReader *reader, char **text, const char *fault)
{

    char *joined = NULL;
    char *larger;
    unsigned long length = 0;
    unsigned long at;
    const char *characters;

    if (reader->token != FGD_READER_STRING) {
        return fgd_reader_fail(reader, fault);
    }
    for (;;) {
        if (reader->token_length > ULONG_MAX - 1 - length) {
            free(joined);
            return fgd_reader_fail(reader, "out of memory");
        }
        larger = (char *)realloc(joined, length + reader->token_length + 1);
        if (larger == NULL) {
            free(joined);
            return fgd_reader_fail(reader, "out of memory");
        }
        joined = larger;
        characters = reader->text + reader->start;
        for (at = 0; at < reader->token_length; at++) {
            if (characters[at] == '\\' && at + 1 < reader->token_length
                && characters[at + 1] == '"') {
                at++;
            }
            joined[length++] = characters[at];
        }
        joined[length] = '\0';
        if (!fgd_reader_advance(reader)) {
            free(joined);
            return 0;
        }
        if (reader->token != FGD_READER_PLUS) {
            break;
        }
        if (!fgd_reader_advance(reader)) {
            free(joined);
            return 0;
        }
        if (reader->token != FGD_READER_STRING) {
            free(joined);
            return fgd_reader_fail(reader, "a + is not followed by a string");
        }
    }
    *text = joined;
    return 1;
}

/* Reads a name, a number or a string into `*word`. Refuses anything
   else, and a name when `names` is 0, with `fault`. */
static int fgd_reader_take_value(
    FgdReader *reader, FgdWord *word, int names, const char *fault)
{
    if (reader->token == FGD_READER_STRING) {
        word->kind = FGD_WORD_STRING;
        return fgd_reader_take_string(reader, &word->text, fault);
    }
    if (reader->token != FGD_READER_WORD) {
        return fgd_reader_fail(reader, fault);
    }
    if (fgd_reader_word_is_number(reader)) {
        word->kind = FGD_WORD_NUMBER;
        if (!fgd_reader_take_word_text(reader, &word->text)) {
            return 0;
        }
        word->number = strtod(word->text, NULL);
        return 1;
    }
    if (!fgd_reader_word_is_name(reader)) {
        return fgd_reader_fail(reader, "a word is neither a name nor a number");
    }
    if (!names) {
        return fgd_reader_fail(reader, fault);
    }
    word->kind = FGD_WORD_NAME;
    return fgd_reader_take_word_text(reader, &word->text);
}

/* Reads a number into `*word`, refusing anything else, and a number
   with a decimal point when `whole` is 1, with `fault`. */
static int fgd_reader_take_number(
    FgdReader *reader, FgdWord *word, int whole, const char *fault)
{

    int number;

    if (reader->token != FGD_READER_WORD) {
        return fgd_reader_fail(reader, fault);
    }
    number = whole
        ? fgd_reader_word_is_whole_number(reader)
        : fgd_reader_word_is_number(reader);
    if (!number) {
        return fgd_reader_fail(reader, fault);
    }
    return fgd_reader_take_value(reader, word, 0, fault);
}

/* Makes room in an array of `*room` items of `size` bytes for item
   number `count`, doubling the room when it is full and setting the
   new room to zero, so that a free finds NULL pointers in items not
   yet read. Returns the array, which may have moved, or NULL when
   memory runs out; the old array is then still valid. */
static void *fgd_reader_make_room(
    FgdReader *reader, void *items, long *room, long count, size_t size)
{

    char *larger;
    long new_room;

    if (count < *room) {
        return items;
    }
    if (*room > LONG_MAX / 2) {
        fgd_reader_fail(reader, "out of memory");
        return NULL;
    }
    new_room = *room == 0 ? 4 : *room * 2;
    if ((unsigned long)new_room > (size_t)-1 / size) {
        fgd_reader_fail(reader, "out of memory");
        return NULL;
    }
    larger = (char *)realloc(items, (size_t)new_room * size);
    if (larger == NULL) {
        fgd_reader_fail(reader, "out of memory");
        return NULL;
    }
    memset(larger + (size_t)*room * size, 0, (size_t)(new_room - *room) * size);
    *room = new_room;
    return larger;
}

/* Reads a class property: its keyword, then its arguments in brackets.
   Each argument is one or more names, numbers and strings, and commas
   separate the arguments. */
static int fgd_reader_class_property(
    FgdReader *reader, FgdClassProperty *property)
{

    long argument_room = 0;
    long word_room;
    FgdArgument *argument;
    void *items;

    property->line = reader->token_line;
    if (!fgd_reader_take_name(
            reader, &property->keyword, "a class property is not a name")
        || !fgd_reader_expect(
            reader,
            FGD_READER_OPEN,
            "a class property's keyword is not followed by (")) {
        return 0;
    }
    if (reader->token == FGD_READER_CLOSE) {
        return fgd_reader_advance(reader);
    }
    for (;;) {
        items = fgd_reader_make_room(
            reader,
            property->arguments,
            &argument_room,
            property->argument_count,
            sizeof *argument);
        if (items == NULL) {
            return 0;
        }
        property->arguments = (FgdArgument *)items;
        argument = &property->arguments[property->argument_count++];
        word_room = 0;
        while (reader->token == FGD_READER_WORD
            || reader->token == FGD_READER_STRING) {
            items = fgd_reader_make_room(
                reader,
                argument->words,
                &word_room,
                argument->word_count,
                sizeof *argument->words);
            if (items == NULL) {
                return 0;
            }
            argument->words = (FgdWord *)items;
            if (!fgd_reader_take_value(
                reader, &argument->words[argument->word_count++], 1, "")) {
                return 0;
            }
        }
        if (argument->word_count == 0) {
            return fgd_reader_fail(
                reader,
                "an argument of a class property is empty or not a name, "
                "number or string");
        }
        if (reader->token == FGD_READER_CLOSE) {
            return fgd_reader_advance(reader);
        }
        if (!fgd_reader_expect(
            reader,
            FGD_READER_COMMA,
            "a class property's argument is not followed by , or )")) {
            return 0;
        }
    }
}

/* The property types the reader knows, by their names in lower case. */
static const struct {
    const char *name;
    FgdPropertyType type;
} fgd_reader_types[] = {
    {"string", FGD_TYPE_STRING},
    {"integer", FGD_TYPE_INTEGER},
    {"float", FGD_TYPE_FLOAT},
    {"choices", FGD_TYPE_CHOICES},
    {"flags", FGD_TYPE_FLAGS},
    {"color255", FGD_TYPE_COLOR255},
    {"color1", FGD_TYPE_COLOR1},
    {"studio", FGD_TYPE_STUDIO},
    {"sprite", FGD_TYPE_SPRITE},
    {"sound", FGD_TYPE_SOUND},
    {"decal", FGD_TYPE_DECAL},
    {"sky", FGD_TYPE_SKY},
    {"target_source", FGD_TYPE_TARGET_SOURCE},
    {"target_destination", FGD_TYPE_TARGET_DESTINATION},
    {"target_generic", FGD_TYPE_TARGET_GENERIC},
    {"vector", FGD_TYPE_VECTOR},
    {"angle", FGD_TYPE_ANGLE},
    {"scale", FGD_TYPE_SCALE},
    {"texture", FGD_TYPE_TEXTURE},
    {"script", FGD_TYPE_SCRIPT}
};

/* Reads a `choices` property's list: `=`, `[`, then choices, each a
   value, `:` and a caption, and an optional `:` and help text, then
   `]`. */
static int fgd_reader_choices(FgdReader *reader, FgdProperty *property)
{

    long room = 0;
    FgdChoice *choice;
    void *items;

    if (!fgd_reader_expect(
        reader,
        FGD_READER_EQUALS,
        "a choices property is not followed by = and its list")
        || !fgd_reader_expect(
            reader,
            FGD_READER_OPEN_LIST,
            "a choices property's = is not followed by [")) {
        return 0;
    }
    while (reader->token != FGD_READER_CLOSE_LIST) {
        items = fgd_reader_make_room(
            reader,
            property->choices,
            &room,
            property->choice_count,
            sizeof *choice);
        if (items == NULL) {
            return 0;
        }
        property->choices = (FgdChoice *)items;
        choice = &property->choices[property->choice_count++];
        choice->line = reader->token_line;
        if (!fgd_reader_take_value(
            reader,
            &choice->value,
            0,
            "a choice's value is not a number or a string, or ] is missing")
            || !fgd_reader_expect(
                reader,
                FGD_READER_COLON,
                "a choice's value is not followed by :")
            || !fgd_reader_take_string(
                reader,
                &choice->caption,
                "a choice's caption is not a string")) {
            return 0;
        }
        if (reader->token == FGD_READER_COLON
            && (!fgd_reader_advance(reader)
                || !fgd_reader_take_string(
                    reader,
                    &choice->help,
                    "a choice's help text is not a string"))) {
            return 0;
        }
    }
    return fgd_reader_advance(reader);
}

/* Reads a `flags` property's list: `=`, `[`, then flags, each a bit,
   `:` and a caption, an optional `:` and number saying whether it is
   set by default, and an optional `:` and help text, then `]`. */
static int fgd_reader_flags(FgdReader *reader, FgdProperty *property)
{

    long room = 0;
    FgdFlag *flag;
    void *items;

    if (!fgd_reader_expect(
        reader,
        FGD_READER_EQUALS,
        "a flags property is not followed by = and its list")
        || !fgd_reader_expect(
            reader,
            FGD_READER_OPEN_LIST,
            "a flags property's = is not followed by [")) {
        return 0;
    }
    while (reader->token != FGD_READER_CLOSE_LIST) {
        items = fgd_reader_make_room(
            reader, property->flags, &room, property->flag_count, sizeof *flag);
        if (items == NULL) {
            return 0;
        }
        property->flags = (FgdFlag *)items;
        flag = &property->flags[property->flag_count++];
        flag->line = reader->token_line;
        if (!fgd_reader_take_number(
            reader,
            &flag->bit,
            1,
            "a flag's bit is not a whole number, or ] is missing")
            || !fgd_reader_expect(
                reader, FGD_READER_COLON, "a flag's bit is not followed by :")
            || !fgd_reader_take_string(
                reader, &flag->caption, "a flag's caption is not a string")) {
            return 0;
        }
        if (reader->token != FGD_READER_COLON) {
            continue;
        }
        if (!fgd_reader_advance(reader)) {
            return 0;
        }
        if (reader->token == FGD_READER_WORD) {
            if (!fgd_reader_take_number(
                reader,
                &flag->set_by_default,
                0,
                "a flag's default is not a number")) {
                return 0;
            }
            if (reader->token != FGD_READER_COLON) {
                continue;
            }
            if (!fgd_reader_advance(reader)) {
                return 0;
            }
        }
        if (!fgd_reader_take_string(
            reader, &flag->help, "a flag's help text is not a string")) {
            return 0;
        }
    }
    return fgd_reader_advance(reader);
}

/* Reads what follows a property's type, each part optional: `:` and a
   caption, `:` and a default, and `:` and a help text. A part may be
   left empty, keeping the place of a later one, as in `: : : "Help"`;
   an empty default must be followed by a help text. */
static int fgd_reader_property_texts(FgdReader *reader, FgdProperty *property)
{
    if (reader->token != FGD_READER_COLON) {
        return 1;
    }
    if (!fgd_reader_advance(reader)) {
        return 0;
    }
    if (reader->token != FGD_READER_COLON
        && !fgd_reader_take_string(
            reader,
            &property->caption,
            "a property's caption is not a string")) {
        return 0;
    }
    if (reader->token != FGD_READER_COLON) {
        return 1;
    }
    if (!fgd_reader_advance(reader)) {
        return 0;
    }
    if (reader->token == FGD_READER_COLON) {
        property->default_value.kind = FGD_WORD_EMPTY;
    } else if (!fgd_reader_take_value(
        reader,
        &property->default_value,
        0,
        "a property's default is not a number or a string")) {
        return 0;
    }
    if (reader->token != FGD_READER_COLON) {
        return 1;
    }
    return fgd_reader_advance(reader)
        && fgd_reader_take_string(
            reader, &property->help, "a property's help text is not a string");
}

/* Reads a property: its name and its type in brackets. A `flags`
   property then has its list. Any other property then has its caption,
   default and help text, and a `choices` property then has its list. */
static int fgd_reader_property(FgdReader *reader, FgdProperty *property)
{

    size_t i;

    property->line = reader->token_line;
    if (!fgd_reader_take_name(
            reader, &property->name, "a property's name is not a name")
        || !fgd_reader_expect(
            reader,
            FGD_READER_OPEN,
            "a property's name is not followed by (")) {
        return 0;
    }
    property->type = FGD_TYPE_OTHER;
    for (i = 0; i < sizeof fgd_reader_types / sizeof fgd_reader_types[0]; i++) {
        if (fgd_reader_word_is(reader, fgd_reader_types[i].name)) {
            property->type = fgd_reader_types[i].type;
        }
    }
    if (!fgd_reader_take_name(
            reader, &property->type_name, "a property's type is not a name")
        || !fgd_reader_expect(
            reader,
            FGD_READER_CLOSE,
            "a property's type is not followed by )")) {
        return 0;
    }
    if (property->type == FGD_TYPE_FLAGS) {
        return fgd_reader_flags(reader, property);
    }
    if (!fgd_reader_property_texts(reader, property)) {
        return 0;
    }
    if (property->type == FGD_TYPE_CHOICES) {
        return fgd_reader_choices(reader, property);
    }
    if (reader->token == FGD_READER_EQUALS) {
        return fgd_reader_fail(
            reader,
            "a property that is not choices or flags is followed by a list");
    }
    return 1;
}

/* Reads a class, from the word after its `@`: its kind, its class
   properties, `=`, its name, an optional `:` and description, an
   optional `:` and help text, then its properties in `[` and `]`. */
static int fgd_reader_class(FgdReader *reader, FgdClass *class_)
{

    long room = 0;
    void *items;

    if (fgd_reader_word_is(reader, "baseclass")) {
        class_->kind = FGD_CLASS_BASE;
    } else if (fgd_reader_word_is(reader, "pointclass")) {
        class_->kind = FGD_CLASS_POINT;
    } else {
        class_->kind = FGD_CLASS_SOLID;
    }
    if (!fgd_reader_advance(reader)) {
        return 0;
    }
    while (reader->token == FGD_READER_WORD) {
        items = fgd_reader_make_room(
            reader,
            class_->class_properties,
            &room,
            class_->class_property_count,
            sizeof *class_->class_properties);
        if (items == NULL) {
            return 0;
        }
        class_->class_properties = (FgdClassProperty *)items;
        if (!fgd_reader_class_property(
            reader,
            &class_->class_properties[class_->class_property_count++])) {
            return 0;
        }
    }
    if (!fgd_reader_expect(
        reader,
        FGD_READER_EQUALS,
        "a class's kind and class properties are not followed by =")
        || !fgd_reader_take_name(
            reader, &class_->name, "a class's name is not a name")) {
        return 0;
    }
    if (reader->token == FGD_READER_COLON) {
        if (!fgd_reader_advance(reader)
            || !fgd_reader_take_string(
                reader,
                &class_->description,
                "a class's description is not a string")) {
            return 0;
        }
        if (reader->token == FGD_READER_COLON
            && (!fgd_reader_advance(reader)
                || !fgd_reader_take_string(
                    reader,
                    &class_->help,
                    "a class's help text is not a string"))) {
            return 0;
        }
    }
    if (!fgd_reader_expect(
        reader,
        FGD_READER_OPEN_LIST,
        "a class's name and description are not followed by [")) {
        return 0;
    }
    room = 0;
    while (reader->token != FGD_READER_CLOSE_LIST) {
        if (reader->token != FGD_READER_WORD) {
            return fgd_reader_fail(
                reader, "a class's properties are not followed by ]");
        }
        items = fgd_reader_make_room(
            reader,
            class_->properties,
            &room,
            class_->property_count,
            sizeof *class_->properties);
        if (items == NULL) {
            return 0;
        }
        class_->properties = (FgdProperty *)items;
        if (!fgd_reader_property(
            reader, &class_->properties[class_->property_count++])) {
            return 0;
        }
    }
    return fgd_reader_advance(reader);
}

/* Reads a directive, from the word after its `@`. */
static int fgd_reader_directive(FgdReader *reader, FgdDirective *directive)
{

    long room = 0;
    FgdMainSetting *setting;
    void *items;

    if (fgd_reader_word_is(reader, "include")) {
        directive->kind = FGD_DIRECTIVE_INCLUDE;
        return fgd_reader_advance(reader)
            && fgd_reader_take_string(
                reader,
                &directive->path,
                "@include is not followed by a string");
    }
    if (fgd_reader_word_is(reader, "mapsize")) {
        directive->kind = FGD_DIRECTIVE_MAPSIZE;
        return fgd_reader_advance(reader)
            && fgd_reader_expect(
                reader, FGD_READER_OPEN, "@mapsize is not followed by (")
            && fgd_reader_take_number(
                reader,
                &directive->lowest,
                0,
                "@mapsize's lowest coordinate is not a number")
            && fgd_reader_expect(
                reader,
                FGD_READER_COMMA,
                "@mapsize's lowest coordinate is not followed by ,")
            && fgd_reader_take_number(
                reader,
                &directive->highest,
                0,
                "@mapsize's highest coordinate is not a number")
            && fgd_reader_expect(
                reader,
                FGD_READER_CLOSE,
                "@mapsize's highest coordinate is not followed by )");
    }
    directive->kind = FGD_DIRECTIVE_MAIN;
    if (!fgd_reader_advance(reader)
        || !fgd_reader_expect(
            reader, FGD_READER_EQUALS, "@Main is not followed by =")
        || !fgd_reader_expect(
            reader, FGD_READER_OPEN_LIST, "@Main's = is not followed by [")) {
        return 0;
    }
    while (reader->token != FGD_READER_CLOSE_LIST) {
        items = fgd_reader_make_room(
            reader,
            directive->settings,
            &room,
            directive->setting_count,
            sizeof *setting);
        if (items == NULL) {
            return 0;
        }
        directive->settings = (FgdMainSetting *)items;
        setting = &directive->settings[directive->setting_count++];
        setting->line = reader->token_line;
        if (!fgd_reader_take_name(
            reader,
            &setting->name,
            "an @Main setting's name is not a name, or ] is missing")
            || !fgd_reader_expect(
                reader,
                FGD_READER_COLON,
                "an @Main setting's name is not followed by :")
            || !fgd_reader_take_value(
                reader,
                &setting->value,
                0,
                "an @Main setting's value is not a number or a string")) {
            return 0;
        }
    }
    return fgd_reader_advance(reader);
}

/* Reads every class and directive, in text order. */
static int fgd_reader_file(FgdReader *reader, FgdFile *file)
{

    long class_room = 0;
    long directive_room = 0;
    unsigned long line;
    void *items;

    if (reader->length != 0
        && memchr(reader->text, '\0', reader->length) != NULL) {
        reader->token_line = 1;
        return fgd_reader_fail(reader, "the text holds a zero byte");
    }
    if (!fgd_reader_advance(reader)) {
        return 0;
    }
    while (reader->token != FGD_READER_END) {
        line = reader->token_line;
        if (!fgd_reader_expect(
            reader,
            FGD_READER_AT,
            "expected @ to start a class or a directive")) {
            return 0;
        }
        if (fgd_reader_word_is(reader, "baseclass")
            || fgd_reader_word_is(reader, "pointclass")
            || fgd_reader_word_is(reader, "solidclass")) {
            items = fgd_reader_make_room(
                reader,
                file->classes,
                &class_room,
                file->class_count,
                sizeof *file->classes);
            if (items == NULL) {
                return 0;
            }
            file->classes = (FgdClass *)items;
            file->classes[file->class_count].line = line;
            if (!fgd_reader_class(
                reader, &file->classes[file->class_count++])) {
                return 0;
            }
        } else if (fgd_reader_word_is(reader, "include")
            || fgd_reader_word_is(reader, "mapsize")
            || fgd_reader_word_is(reader, "main")) {
            items = fgd_reader_make_room(
                reader,
                file->directives,
                &directive_room,
                file->directive_count,
                sizeof *file->directives);
            if (items == NULL) {
                return 0;
            }
            file->directives = (FgdDirective *)items;
            file->directives[file->directive_count].line = line;
            file->directives[file->directive_count].classes_before =
                file->class_count;
            if (!fgd_reader_directive(
                reader, &file->directives[file->directive_count++])) {
                return 0;
            }
        } else {
            return fgd_reader_fail(
                reader,
                "the word after @ is not a class kind or a directive this "
                "reader covers");
        }
    }
    return 1;
}

FgdFile *fgd_read(const char *text, unsigned long length, FgdProblem *problem)
{

    FgdReader reader;
    FgdFile *file;

    reader.text = text;
    reader.length = length;
    reader.offset = 0;
    reader.line = 1;
    reader.token = FGD_READER_END;
    reader.start = 0;
    reader.token_length = 0;
    reader.token_line = 1;
    reader.fault = NULL;
    reader.fault_line = 0;
    file = (FgdFile *)calloc(1, sizeof *file);
    if (file == NULL) {
        fgd_reader_fail(&reader, "out of memory");
    } else if (!fgd_reader_file(&reader, file)) {
        fgd_free(file);
        file = NULL;
    }
    if (file == NULL && problem != NULL) {
        problem->fault = reader.fault;
        problem->line = reader.fault_line;
    }
    return file;
}

/* Frees one class property and its arguments. */
static void fgd_reader_free_class_property(FgdClassProperty *property)
{

    long i;
    long j;

    free(property->keyword);
    if (property->arguments == NULL) {
        return;
    }
    for (i = 0; i < property->argument_count; i++) {
        if (property->arguments[i].words != NULL) {
            for (j = 0; j < property->arguments[i].word_count; j++) {
                free(property->arguments[i].words[j].text);
            }
            free(property->arguments[i].words);
        }
    }
    free(property->arguments);
}

/* Frees one property, its choices and its flags. */
static void fgd_reader_free_property(FgdProperty *property)
{

    long i;

    free(property->name);
    free(property->type_name);
    free(property->caption);
    free(property->default_value.text);
    free(property->help);
    if (property->choices != NULL) {
        for (i = 0; i < property->choice_count; i++) {
            free(property->choices[i].value.text);
            free(property->choices[i].caption);
            free(property->choices[i].help);
        }
        free(property->choices);
    }
    if (property->flags != NULL) {
        for (i = 0; i < property->flag_count; i++) {
            free(property->flags[i].bit.text);
            free(property->flags[i].caption);
            free(property->flags[i].set_by_default.text);
            free(property->flags[i].help);
        }
        free(property->flags);
    }
}

/* Frees one class and everything in it. */
static void fgd_reader_free_class(FgdClass *class_)
{

    long i;

    if (class_->class_properties != NULL) {
        for (i = 0; i < class_->class_property_count; i++) {
            fgd_reader_free_class_property(&class_->class_properties[i]);
        }
        free(class_->class_properties);
    }
    free(class_->name);
    free(class_->description);
    free(class_->help);
    if (class_->properties != NULL) {
        for (i = 0; i < class_->property_count; i++) {
            fgd_reader_free_property(&class_->properties[i]);
        }
        free(class_->properties);
    }
}

/* Frees one directive and everything in it. */
static void fgd_reader_free_directive(FgdDirective *directive)
{

    long i;

    free(directive->path);
    free(directive->lowest.text);
    free(directive->highest.text);
    if (directive->settings != NULL) {
        for (i = 0; i < directive->setting_count; i++) {
            free(directive->settings[i].name);
            free(directive->settings[i].value.text);
        }
        free(directive->settings);
    }
}

void fgd_free(FgdFile *file)
{

    long i;

    if (file == NULL) {
        return;
    }
    if (file->classes != NULL) {
        for (i = 0; i < file->class_count; i++) {
            fgd_reader_free_class(&file->classes[i]);
        }
        free(file->classes);
    }
    if (file->directives != NULL) {
        for (i = 0; i < file->directive_count; i++) {
            fgd_reader_free_directive(&file->directives[i]);
        }
        free(file->directives);
    }
    free(file);
}

#endif /* FGD_READER_IMPLEMENTATION */
