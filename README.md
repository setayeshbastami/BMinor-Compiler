# B-Minor Compiler Front End

This repository holds my course project for the Principles of Compiler Design course at Amirkabir University of Technology. The project is a front end for the B-Minor language written in C++17 and it grows over three phases.

Phase 1 is complete. It has a hand written lexer and a recursive descent parser with panic mode error recovery and an abstract syntax tree where every node has a location and a type field. On top of the tree there is a syntax highlighter that tells function names apart from variables and writes colored output for the terminal and as a standalone HTML page.

## Requirements

The project needs GNU make and bash and a C++17 compiler such as g++ or clang++. It uses only the standard library. The sanitizer build needs a compiler with AddressSanitizer and UndefinedBehaviorSanitizer which both g++ and clang++ have on Linux. On Windows the project builds inside WSL.

## Building

The Makefile uses g++ when it is installed and clang++ otherwise. On my machine I build it inside WSL Ubuntu with clang++.

```bash
make
```

The executable is placed in the build folder.

```bash
./build/bminor --help
```

## Usage

The program reads one B-Minor source file and the options choose what it prints. Error messages always go to standard error so they never mix with the output.

| option | output |
|---|---|
| `--tokens` | the token stream with the location of every token |
| `--ast` | the abstract syntax tree |
| `--ansi` | the source with colors for the terminal |
| `--html <file>` | the source as a highlighted HTML page |
| `-h` or `--help` | the list of options |

| exit status | meaning |
|---|---|
| 0 | the file has no errors |
| 1 | the file has at least one lexical or syntax error |
| 2 | the command line is wrong or a file cannot be read or written |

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

## Sample programs and outputs

The examples folder has two groups of sample programs. The files in examples/valid are correct B-Minor programs that together use every part of the language. The files in examples/invalid have lexical and syntax errors on purpose so they show the error messages and the recovery of the lexer and the parser.

| file | what it shows |
|---|---|
| valid/factorial.bminor | the example from the project spec |
| valid/arrays.bminor | arrays and nested initializers and loops and indexing |
| valid/strings_and_chars.bminor | string and character literals with every escape |
| valid/scopes.bminor | function names and variables with the same name in different scopes |
| valid/operators.bminor | every operator and the precedence levels and comments |
| invalid/lexer_recovery.bminor | the lexer example from the project spec |
| invalid/lexical_errors.bminor | every kind of lexical error |
| invalid/missing_tokens.bminor | missing separators and brackets |
| invalid/statements.bminor | wrong statements like while and nested functions |
| invalid/syntax_recovery.bminor | several independent syntax errors in one file |

The folder examples/output holds the output of the compiler for every sample. For each program there is the token stream in a tokens file and the error messages with the exit status in an errors file and the tree in an ast file. The highlighted source is in an ansi file and in an html file. The ansi files can be shown with cat in a terminal and the html files can be opened in a browser.

```bash
cat examples/output/valid/scopes.ansi
```

## Grammar

The grammar of the parser is written in EBNF in [docs/grammar.ebnf](docs/grammar.ebnf). The file [docs/grammar.md](docs/grammar.md) explains how I designed it and lists the FIRST and FOLLOW sets and the two places where one token of lookahead is not enough. It also describes the synchronizing sets that the parser uses to recover from syntax errors.

The operators have the same precedence and associativity as in C. The table goes from the strongest binding to the weakest one. C has no `^` operator so it keeps its own place right below the unary operators.

| level | operators | associativity |
|---|---|---|
| 1 | `a[i]` and `f(x)` and postfix `++` and `--` | left |
| 2 | unary `-` and `!` | right |
| 3 | `^` | right |
| 4 | `*` `/` `%` | left |
| 5 | `+` `-` | left |
| 6 | `<` `<=` `>` `>=` | left |
| 7 | `==` `!=` | left |
| 8 | `&&` | left |
| 9 | `\|\|` | left |
| 10 | `=` | right |

In phase 1 all six comparisons shared one level and the two logical operators also shared one level. This was fixed at the start of phase 2 so for example `a || b && c` is now read as `a || (b && c)`.

## Documentation

| file | contents |
|---|---|
| docs/grammar.ebnf | the grammar of the parser in EBNF |
| docs/grammar.md | the design of the grammar and the FIRST and FOLLOW sets and the error recovery |
| docs/phase1-document.pdf | the technical document of phase 1 in Persian |

The Persian document explains the requirements of the project and my own assumptions in separate sections. It then covers the lexer and the grammar and the parser and the error recovery and the tree and the highlighter and the tests.

## Project structure

| path | contents |
|---|---|
| src/common | source files and locations and the diagnostic engine |
| src/lexer | tokens and the lexer and the token stream printer |
| src/parser | the recursive descent parser and its error recovery |
| src/ast | the tree nodes and the visitors and the tree printer |
| src/highlight | token roles and the ANSI and HTML renderers |
| src/driver | the command line and the main function |
| tests | the test framework and the unit tests and the golden script |
| examples | sample programs and their generated outputs |
| docs | the grammar and the Persian technical document |

## Testing

The unit tests use a small test framework that lives in the tests folder so the project needs no outside library. This command builds the tests and runs all of them from the repository root.

```bash
make test
```

The test program can also run a subset of the tests. Each argument is matched against the suite and test names and a test runs when any argument appears in its name.

```bash
./build/bminor_tests lexer
```

The unit tests also include a robustness suite. It builds hundreds of random token sequences and random byte strings and correct programs with random edits from fixed seeds. For each input it checks that nothing crashes and that the tokens cover the source and that both highlighted outputs give back the exact source text.

The golden test runs the compiler on every sample program and compares each output with the saved file in examples/output. It also checks that valid samples exit with status 0 and invalid samples exit with status 1.

```bash
make golden
```

After a change that is meant to alter the output the saved files can be written again. I always read the new files with git diff before I commit them.

```bash
make golden-update
```

This command runs the unit tests and the golden test together.

```bash
make check
```

The project can also be built with AddressSanitizer and UndefinedBehaviorSanitizer in a separate build-sanitize folder. This target runs all unit tests and the golden test with that build and fails on the first memory error or undefined behavior.

```bash
make sanitize
```

This command removes both build folders.

```bash
make clean
```
