# CLOX

This is my attempt at learning how interpreters work by following [Crafting Interpreters](https://craftinginterpreters.com/) by Robert Nystrom.

In particular, this repo contains the second part of the book, which is an implementation of a bytecode VM for the Lox language in C.

Honestly, compared to the Java version, this was pretty hard to wrap my head around, and my source files are filled with comments from me trying to understand things and noting them down for whenever I visit again.

Overall, a must-read for people who are interested in compilers.

## Building

You just need a Unix-based machine with `make` and `gcc` installed, that's it.

1. Clone the repo
2. `cd` into the folder
3. Run:

```bash
make
```

That's it. Then you can use it as a REPL by typing:

```bash
./clox
```

or run a file:

```bash
./clox test.clox
```

:)