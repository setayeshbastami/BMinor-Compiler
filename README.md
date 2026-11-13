# B-Minor Compiler Front End

This repository holds my course project for the Principles of Compiler Design course at Amirkabir University of Technology. The project is a front end for the B-Minor language written in C++17 and it grows over three phases.

## Building

The project builds with GNU make and any C++17 compiler. On my machine I build it inside WSL Ubuntu with clang++.

```bash
make
```

The executable is placed in the build folder.

```bash
./build/bminor --help
```

## Usage

To see the token stream that the lexer produces for a source file run this command.

```bash
./build/bminor --tokens examples/valid/factorial.bminor
```

Every token is printed with its file name and line and column. Lexical errors are printed to standard error and the program keeps scanning after each one.

## Grammar

The grammar of the parser is written in EBNF in [docs/grammar.ebnf](docs/grammar.ebnf). The file [docs/grammar.md](docs/grammar.md) explains how I designed it and lists the FIRST and FOLLOW sets and the two places where one token of lookahead is not enough.

## Testing

The unit tests use a small test framework that lives in the tests folder so the project needs no outside library. This command builds the tests and runs all of them from the repository root.

```bash
make test
```

The test program can also run a subset of the tests. Each argument is matched against the suite and test names and a test runs when any argument appears in its name.

```bash
./build/bminor_tests lexer
```
