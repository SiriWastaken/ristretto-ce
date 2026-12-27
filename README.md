# Ristretto CE

A small Java virtual machine for the TI-84 Plus CE. It runs real `.class` files compiled by `javac`.

Not related to [theseus-rs/ristretto](https://github.com/theseus-rs/ristretto), a JVM written in Rust.

## What works in v0.2

- Static methods in one class, including recursion up to about 250 calls deep
- Every basic type except `float`
- `if`, loops, and `switch` on ints, chars and strings
- Arrays of anything, including `int[][]` and `String[]`
- Strings, joining with `+`, and `StringBuilder`
- `System.out.print` and `println`
- `Scanner` for keyboard input: `nextInt`, `nextDouble`, `next`, `nextLine`
- The common methods of `Math`, `String`, `Integer`, `Double` and `Character`. `src/natives.c` has the full list at the bottom.
- Static fields
- Garbage collection, and errors that name the method and line

Not yet: `float`, your own objects, exceptions, `printf`, and text outside ASCII.

On the calculator, `sin`, `cos`, `tan` and fractional powers are good to about 12 digits. Everything else matches Java exactly in the tests.

It is slow: on an emulated eZ80, a simple loop goes around about 6,000 times a second.

## Run on the calculator

You need a JDK, the [CE C toolchain](https://ce-programming.github.io/toolchain/) on your `PATH`, and the CE C libraries on the calculator. The program needs about 55 KB of free RAM to run.

```sh
make
make app JAVA=examples/Fib.java
```

Send `bin/RISTRETO.8xp` and `build/FIB.8xv` to the calculator, run `RISTRETO`, and press the program's number. Hold ON to stop a program that is stuck in a loop.

## Run on a computer

```sh
make host
javac --release 8 -d build examples/Fib.java
build/ristretto build/Fib.class
```

`examples/Chess.java` is the biggest program here: a chess engine that knows all the rules. Type moves like `e2e4`, `u` to undo, `h` for a hint and `q` to quit.

`make check` runs every test and compares the output with real Java.

## Layout

| File | Job |
|---|---|
| `src/classfile.c` | Reads the `.class` file |
| `src/vm.c` | Runs the bytecode |
| `src/heap.c` | Arrays, strings and garbage collection |
| `src/natives.c` | Java library methods, written in C |
| `src/number.c` | Prints numbers the way Java does |
| `src/value.h` | How Java values are stored |
| `src/platform.h` | The only things the VM needs from the machine |
| `src/main.c` | Calculator menu, screen, keyboard and files |
| `host/main.c` | Terminal version |
