# ricc

[![CI](https://github.com/riccardoori11/Compiler/actions/workflows/ci.yml/badge.svg)](https://github.com/riccardoori11/Compiler/actions/workflows/ci.yml)

An interpreter for a small, C-like language with static-style type rules, written
in C++20. The lexer, parser and evaluator are written by hand, and so are the
containers and smart pointers underneath: strings, vectors, hash maps, variants
and reference-counted pointers come from
[my own standard library implementation](https://github.com/riccardoori11/Various-Implementations).

```c
// examples/primes.ricc
bool is_prime(int n) {
    if (n < 2) { return false; }
    int divisor = 2;
    while (divisor * divisor <= n) {
        if (n % divisor == 0) { return false; }
        divisor = divisor + 1;
    }
    return true;
}
```

[`examples/mandelbrot.ricc`](examples/mandelbrot.ricc) draws this:

```text
                                             ...++++...
                                         ......######...
                                     ..........+####+..........
                                  ....+##+##############++.++++.
                               .......+######################+..
                   ..+..............++########################...
                   ....++.++++.....+##########################+...
                 .....++########+++###########################++.
          ........++++########################################+..
   +#######################################################+....
          ........++++########################################+..
                 .....++########+++###########################++.
                   ....++.++++.....+##########################+...
                   ..+..............++########################...
                               .......+######################+..
                                  ....+##+##############++.++++.
                                     ..........+####+..........
                                         ......######...
                                             ...++++...
```

Errors show where they happened:

```text
error: Type mismatch: 'x' is int, but the value is double
  --> demo.ricc:3:9
   |
 3 | int x = 1.5;
   |         ^
```

## Try it

You need CMake 3.16+ and a C++20 compiler (GCC 13+ or Clang 18+).

```sh
git clone https://github.com/riccardoori11/Compiler.git && cd Compiler
cmake -S . -B build && cmake --build build -j4
./build/ricc examples/mandelbrot.ricc   # run a program
./build/ricc                            # or type at a prompt
```

## The language

- **Types:** `int`, `double`, `bool`, `string`, and `void` for functions
- **Variables:** `int x = 1;`, then `x = x + 1;`. A variable keeps its declared type.
- **Control flow:** `if` / `else if` / `else`, `while`, `return`
- **Functions:** typed parameters and return values, recursion, and functions inside
  functions that can read and change the variables around them
- **Operators:** `+ - * / %`, `== != < <= > >=`, `! && ||` (the last two short-circuit)
- **Output:** `print(a, b, ...)`

An `int` is widened where a `double` is declared; nothing else converts on its own.
Integer overflow and division by zero are errors, never undefined behaviour.

## How it works

```text
source --> Lexer --> tokens --> Parser --> AST --> Evaluator --> values, output
         lexer.hpp            parser.hpp  ast.hpp  evaluator.hpp
                                                        |
                                                        v
                                            Environment (nested scopes)
                                               environment.hpp
```

- **Parsing** uses precedence climbing (a Pratt parser), so `2 + 3 * 4` nests correctly
  without one grammar function per precedence level.
- **Values** are a `ricc::variant`. Operators use `ricc::visit` with `if constexpr`, so the
  compiler generates the code for each pair of types.
- **Scopes** are reference-counted frames linked to their parent. A frame owns its functions,
  so functions hold only a *weak* reference back, which avoids an ownership cycle. The
  evaluator keeps captured frames alive, so an inner function never sees a dead scope.
- **Deep recursion** is counted. Runaway recursion or absurd nesting gives an error
  instead of overflowing the C++ stack.

### What I learned from building it on my own library

- My first `unordered_map` never grew past 16 buckets. Using it here exposed that: a
  program with 20,000 variables took 360 ms. With rehashing it takes 51 ms, the same as
  with `std::unordered_map`.
- The evaluator found each node's type with a chain of `dynamic_cast`s. Comparing the exact
  type instead made a loop of a million steps about 4 times faster (2.3 s to 0.56 s).

## Tests

```sh
ctest --test-dir build --output-on-failure
cmake -S . -B build-san -DCMAKE_BUILD_TYPE=Debug -DENABLE_SANITIZERS=ON   # ASan + UBSan
```

50 CTest cases cover the lexer, parser, evaluator, object lifetimes, error positions, the
prompt and every example program. CI runs them with GCC and Clang, and with the address,
undefined-behaviour and leak sanitizers. See [tests/README.md](tests/README.md).

## Limits

- It walks the syntax tree directly. A bytecode compiler and virtual machine would be the
  next big step for speed.
- Types are checked while the program runs, not before.
- There are no arrays, no `for` loops and no `break`.
- Scopes captured by functions are kept until the program ends.

## Credits

Started by following *Writing an Interpreter in Go* by Thorsten Ball, in C++ instead of Go.
I used AI tools along the way: Codex and Claude wrote the tests, and Claude helped with the
later language features, the error messages and this README.
My design notes and sketches are in [docs/notes](docs/notes).
