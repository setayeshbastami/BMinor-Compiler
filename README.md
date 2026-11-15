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

To see the abstract syntax tree that the parser builds run this command.

```bash
./build/bminor --ast examples/valid/factorial.bminor
```

Each node is printed with its fields and its line and column. Every node also has a type field that stays null in this phase because types are checked in phase 2. Syntax errors are printed to standard error in the same format as lexical errors. The program exits with status 0 when the file has no errors and with status 1 when it has any lexical or syntax error.

The parser does not stop at the first syntax error. It uses panic mode recovery so every independent error in the file is reported and the tree still holds the parts that were parsed correctly. This example has five different mistakes and all of them are reported in one run.

```bash
./build/bminor examples/invalid/syntax_recovery.bminor
```

## Syntax highlighting

The highlighter colors the source by the role of each token. Keywords and type names and literals and operators and comments get their color from the lexer. Identifiers get their color from the AST so a function name is yellow where it is declared and where it is used while a variable keeps the default color of the terminal. Names are looked up through the scopes of the program so a parameter or a local variable that has the same name as a function is still shown as a variable. Tokens with a lexical or syntax error are red and underlined. This command prints the highlighted source in the terminal.

```bash
./build/bminor --ansi examples/valid/factorial.bminor
```

The orange and green and gray colors use the 256 color mode of the terminal which almost every modern terminal supports.

The same highlighting can be written as a standalone HTML page. The page has the source in a pre element with one span for each token and an embedded style sheet. It has no JavaScript and loads nothing from the network so it can be opened from disk in any browser. Line numbers are shown next to the code and tokens with errors have a tooltip with the error message. When the file has errors the page also lists them with links to their lines.

```bash
./build/bminor --html build/factorial.html examples/valid/factorial.bminor
```

The page is written to the build folder here so it stays out of version control. Using - as the file name writes the page to standard output instead of a file.

## Grammar

The grammar of the parser is written in EBNF in [docs/grammar.ebnf](docs/grammar.ebnf). The file [docs/grammar.md](docs/grammar.md) explains how I designed it and lists the FIRST and FOLLOW sets and the two places where one token of lookahead is not enough. It also describes the synchronizing sets that the parser uses to recover from syntax errors.

## Testing

The unit tests use a small test framework that lives in the tests folder so the project needs no outside library. This command builds the tests and runs all of them from the repository root.

```bash
make test
```

The test program can also run a subset of the tests. Each argument is matched against the suite and test names and a test runs when any argument appears in its name.

```bash
./build/bminor_tests lexer
```
