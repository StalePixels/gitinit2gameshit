# For agents using this framework

This repository is a C source library for ZX Spectrum Next programs, with a command line tool that makes and maintains projects. Read the docs before you write code. Do not guess hardware behaviour or function behaviour from names.

## Where to start

1. [README.md](README.md): what the framework is, the build types, the version rules.
2. [docs/getting-started.md](docs/getting-started.md): make a NEX program or a dot command with `tools/sp.py`.
3. [docs/tools.md](docs/tools.md): every `sp.py` command. [docs/gfx.md](docs/gfx.md): image conversion.
4. The doc of each library folder you use, in `docs/`. The README lists them.
5. `examples/`: complete programs, each with a README and a tutorial in `docs/tutorials/`. `examples/songs` has songs for the `tracker` folder.

## Rules that a program must keep

- Use `sp.py` to make projects, add banks and add library functions. `sp.py lib add` also adds the library functions that a function calls.
- Each function doc lists the MMU slots and registers that the function changes, and the library functions that it calls. Those functions must be in the same bank or in main memory. Some functions have strict calling requirements, for example a page layout that the caller must set up first. Keep them exactly.
- When you add a library function: a function that a program calls only at startup must not force itself into main memory (no assembly `SECTION code_user` for setup code). State that other functions read lives in its own file, so the program can link the state in main memory and the setup code in a bank. A C file that must link in main memory has the line `**Links in** main memory.` in its doc section; `sp.py lib add` then puts it, and the functions it calls, in `src/main.lst`.
- Every assembly routine (an `.asm` file, a `__naked` function, an assembly helper inside a C file) declares `__preserves_regs(...)` with exactly the registers it keeps on every path, and the calling convention it is written for: `__z88dk_fastcall` for one argument in HL, `__z88dk_callee` for more, with the routine taking its arguments off the stack. A `__naked` definition carries the same attributes as its declaration. Every routine keeps IX, the compiler's frame pointer. Do not make a routine slower to keep a register. Its doc entry has a **Keeps** line. C functions get no list.
- A comment inside an `__asm` block must not contain an apostrophe. The preprocessor reads it as the start of a character constant. In a block with `#ifndef dotn` / `#else`, the NEX build then assembles both branches one after the other and only warns ("truncated token"), and the dot command build fails.
- An assembly routine carries its idiomatic C equivalent in the same file, commented out beside it, with the same API. A routine whose work C cannot express, such as a NextZXOS call that z88dk gives no C interface for (`sp_drive_map`), has none.
- A dot command is built with `-Ddotn`. Some functions work differently in a dot command, some stop the build with `#error`, and some compile and return an error at run time. The README and the folder docs say which.
- A NEX owns all the RAM and plans its own pages. It never gets pages from NextZXOS: `sp_page_alloc`, `sp_page_free` and `sp_page_run_reserve` stop a NEX build with `#error` ([docs/mem.md](docs/mem.md#ram-in-a-nex)).
- When in doubt, bank it up. Main memory holds only what must stay mapped all the time: the interrupt handler and what it calls, the paging and far-call helpers, and data that code in many banks reads. Everything else goes in a bank. Banks are plentiful and paging is cheap, so a function that one bank calls lives in that bank.
- The generated `Makefile` leaves zsdcc's deeper register allocation search to `make release`, which sets it in `OPT_FLAGS`. The deeper search compiles many times slower.
- Test by reading the machine's memory and registers through the emulator's debugger or scripting interface, not by looking at screenshots. Open a screenshot only for a question about the picture itself.
- After a change, run only the tests that exercise the changed code. Run the whole test suite before a release, not after every change.
- A program knows its Layer 2 mode, so it calls the function for that mode. The library has one function per hardware mode (`sp_l2_256_clear`, `sp_l2_320_clear`, `sp_l2_640_clear`). A function for a mode has that mode's constants built in and does not read the mode from NextReg 0x70. When you add a library function, do not add a generic one that reads the mode.
- Per-mode functions do not check or clip their arguments.
- Where clipping is needed there are both forms: the unchecked function and its `_clip` form; the caller chooses.
- Build with z88dk in the `z88dk/z88dk:latest` Docker image, as the generated Makefile does.

## When something is wrong

When a doc is wrong or missing, or a function does not do what its doc says, report it with the function name, the build type (NEX or dot command), and what you saw. Do not work around it without saying so.
