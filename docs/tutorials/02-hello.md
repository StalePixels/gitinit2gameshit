# 02-hello: a line input and the C string functions

The program is [examples/02-hello](../../examples/02-hello/). It asks for your name and reads it one key at a time. Then it shows a greeting, such as `Hello, Dee!`, in the middle of a row.

You will learn:

- how to build a line input with DELETE and ENTER from `sp_key_edge` and `sp_frame_wait`;
- which codes z88dk's `in_inkey` gives for DELETE and ENTER;
- how to keep a text buffer inside its limit;
- how to make a string with `toupper`, `strcpy`, `strcat` and `strlen` from z88dk's C library, and centre it on a row.

This tutorial adds two things to [01-keys](01-keys.md). It reads text instead of single keys, and it uses the C library's string functions. The tilemap setup, the palette pairs, the frame wait and `sp_key_edge` are the same as in 01-keys, so this tutorial does not explain them again.

## Build

From the root of the repository:

```
cd examples/02-hello
make
```

`make` builds `examples/02-hello/build/debug/hello.nex`, which is the only file you need to run the program. Everything else in `build/` is left over from the build and can be ignored.

The project has the same files as 01-keys, and `src/main.lst` lists the same library functions. The C library functions, which include `toupper`, `strcpy` and the others, are not in `src/main.lst`. They are part of z88dk, and the linker takes them from z88dk's library.

## The screen

`main` sets up the 40x32 text-mode tilemap exactly as 01-keys does, so see [the tilemap in text mode](01-keys.md#the-tilemap-in-text-mode) for the details. It sets four palette pairs: blank, grey text, white for the name and yellow for the greeting. It writes the question and the help text, and then it calls `read_name`.

## The key codes

`sp_key_edge` returns the code that `in_inkey` gives. For letters and SPACE, the code is the ASCII code. A plain key gives lower case, and with CAPS SHIFT the key gives upper case. DELETE and ENTER have control codes.

From [`src/main.c`](../../examples/02-hello/src/main.c):

```c
/* The codes that z88dk's in_inkey gives for these keys. DELETE is CAPS
 * SHIFT + 0 on the key matrix, and the Next's own DELETE key sends the
 * same. */
#define KEY_DELETE 12
#define KEY_ENTER  13
```

These values come from z88dk's key translation table for `in_inkey`. ENTER is 13, and CAPS SHIFT with 0 is 12.

## The buffer

From [`src/main.c`](../../examples/02-hello/src/main.c):

```c
#define NAME_MAX 16
```

From [`src/main.c`](../../examples/02-hello/src/main.c):

```c
static char name[NAME_MAX + 1];

/* "Hello, " (sizeof counts its 0 byte), the name, and "!". */
static char reply[sizeof("Hello, ") + NAME_MAX + 1];
```

A C string ends with a 0 byte, so `name` has one byte more than the longest name. `reply` must hold the longest greeting. `sizeof("Hello, ")` is 8, which is the 7 characters and the 0 byte. After that come `NAME_MAX` characters of the name and one more for `!`. Both sizes come from `NAME_MAX`, so a change to `NAME_MAX` changes both buffers.

Both buffers are `static`, so they live in the program's data, in main memory and not on the stack.

## Reading the name

`read_name` is one loop. Each time round, it draws the cursor, waits one frame and reads one key:

From [`src/main.c`](../../examples/02-hello/src/main.c):

```c
        /* The cursor is the cell after the last character. */
        sp_tmap_blank(NAME_ROW, NAME_COL + len, 1, '_', A_NAME);

        /* One key press per frame at most. sp_key_edge reports a key once,
         * when it goes down, so a held key does not repeat. */
        sp_frame_wait(1);
        key = sp_key_edge(&last);
```

`len` is the number of characters in `name`, and it is also the column of the cursor, counted from `NAME_COL`. The program keeps no separate cursor position, so the screen, the buffer and `len` always agree.

`sp_frame_wait(1)` keeps the loop at one turn per frame, as in 01-keys. [`sp_key_edge`](../input.md#sp_key_edge) reports a key once, in the frame where it goes down, so each press adds exactly one character.

Then the program handles the key:

From [`src/main.c`](../../examples/02-hello/src/main.c):

```c
        if (key == KEY_ENTER && len > 0)
            break;

        if (key == KEY_DELETE && len > 0) {
            /* Erase the cursor. The cell of the removed character becomes
             * the cursor at the top of the loop. */
            sp_tmap_blank(NAME_ROW, NAME_COL + len, 1, ' ', A_BLANK);
            --len;
        } else if ((isalpha(key) || key == ' ') && len < NAME_MAX) {
            /* A full buffer ignores the key: len stops at NAME_MAX. */
            name[len] = key;
            sp_tmap_blank(NAME_ROW, NAME_COL + len, 1, key, A_NAME);
            ++len;
        }
```

- ENTER ends the input only when the name has at least one character.
- DELETE does nothing when the name is empty. Otherwise it erases the cursor cell and makes `len` one smaller. The cell of the removed character is now at `NAME_COL + len`, so the next turn of the loop draws the cursor over it.
- A letter or a space is stored and drawn only while `len < NAME_MAX`, and this one test keeps the name inside the buffer. `isalpha` comes from `<ctype.h>` and is false for 0, so a frame with no new key changes nothing.
- Any other key, such as a digit, is ignored.

`sp_tmap_blank` draws the character. This works because, after `sp_font_rom_copy`, tile n shows character n. See [01-keys](01-keys.md#the-tilemap-in-text-mode).

After the loop, `read_name` ends the string and removes the cursor:

From [`src/main.c`](../../examples/02-hello/src/main.c):

```c
    name[len] = 0;
    sp_tmap_blank(NAME_ROW, NAME_COL + len, 1, ' ', A_BLANK);
    return len;
```

## Making the greeting

From [`src/main.c`](../../examples/02-hello/src/main.c):

```c
    name[0] = toupper(name[0]);
```

`toupper` returns the capital of a lower-case letter and returns any other character unchanged.

From [`src/main.c`](../../examples/02-hello/src/main.c):

```c
    strcpy(reply, "Hello, ");
    strcat(reply, name);
    strcat(reply, "!");
```

`strcpy` copies `"Hello, "` into `reply`, 0 byte and all. Each `strcat` finds the 0 byte at the end of `reply`, then copies the string it was given to that place, followed by a new 0 byte. `reply` was sized for the longest result, so none of these writes goes past its end.

From [`src/main.c`](../../examples/02-hello/src/main.c):

```c
    sp_tmap_text(8, (COLS - strlen(reply)) / 2, reply, A_REPLY);
```

`strlen` counts the characters before the 0 byte. The row has `COLS` cells, which is 40. Starting at `(COLS - length) / 2` leaves the same space on each side, and when the difference is odd, the right side gets one cell more.

## The end of a NEX

From [`src/main.c`](../../examples/02-hello/src/main.c):

```c
    for (;;) {
    }
```

A NEX has nothing to return to, so the program stops in an endless loop. The greeting stays on the screen until the machine is reset.

## Limits

- A held key does not repeat. To type the same letter twice, release the key between the two presses.
- `in_inkey` returns 0 while more than one key is down. See [docs/input.md](../input.md). If you press a new key before you release the last one, it is reported when the last one is released.
- The program reads at most one key per frame.
- The program accepts a name made of spaces only, because the ENTER test checks only that `len` is more than 0.
- The longest greeting is `NAME_MAX` + 8 characters. When `NAME_MAX` is above 32, it does not fit in the 40-column row.

## Try next

- Change `NAME_MAX` to 8. Check that letters after the eighth are ignored.
- Accept digits too by adding `isdigit(key)` to the test. It comes from the same `<ctype.h>`.
- Capitalise every word. After `read_name`, go through `name` and apply `toupper` to each character that follows a space.
- Show the length of the name. Add the function with `python3 ../../tools/sp.py lib add sp_tmap_uint_right main`. Then write `strlen(name)` with [`sp_tmap_uint_right`](../tilemap.md#sp_tmap_uint_right).
- Ask a second question. Call `read_name` again on another row. You need a second `NAME_ROW` value, or a row argument for `read_name`.

## Next

[03-snek](03-snek.md) is a game. It uses the 80x32 tilemap and puts its code in a memory bank.
