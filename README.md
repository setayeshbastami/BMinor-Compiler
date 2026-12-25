# B-Minor Compiler Front End

This repository holds my course project for the Principles of Compiler Design course at Amirkabir University of Technology. The project is a front end for the B-Minor language written in C++17 and it grows over three phases.

Phase 1 is complete. It has a hand written lexer and a recursive descent parser with panic mode error recovery and an abstract syntax tree where every node has a location and a type field. On top of the tree there is a syntax highlighter that tells function names apart from variables and writes colored output for the terminal and as a standalone HTML page.

Phase 2 is complete too. It adds semantic analysis and IntelliSense on top of the tree of phase 1. Diagnostics now have a severity and a phase and a stable code and can be printed as JSON. The next table shows where each part of phase 2 is.

| part of phase 2 | option | code |
|---|---|---|
| symbol table and scopes | `--symbols` | src/semantic/SymbolTable and src/semantic/Scope |
| name resolution in two passes | `--symbols` and `--check` | src/semantic/DeclarationScanner and src/semantic/NameResolver |
| type checking | `--typed-ast` and `--check` | src/semantic/TypeChecker |
| usage warnings and infos | `--check` | src/semantic/UsageChecker |
| code completion | `--complete` | src/intellisense/CompletionContext and src/intellisense/Completion |
| symbol information | `--hover` | src/intellisense/Hover |
| diagnostics | `--check` and `--json` | src/common/Diagnostics |

Every run does the same steps in the same order. The lexer makes the tokens and the parser makes the tree. Then the declaration scan and the name resolution fill the symbol table and the type checker writes the types into the tree and the usage checker looks for variables that are read too early or never. Only after that the chosen output is printed so every option sees the same table and the same types.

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

The program reads one B-Minor source file and the options choose what it prints. Error messages go to standard error so they never mix with the output. The only exception is `--check` and `--json` because there the diagnostics are the output itself.

| option | output |
|---|---|
| `--tokens` | the token stream with the location of every token |
| `--ast` | the abstract syntax tree |
| `--typed-ast` | the same tree with the type of every expression |
| `--symbols` | the symbol table with every scope and the names that were resolved in it |
| `--ansi` | the source with colors for the terminal |
| `--html <file>` | the source as a highlighted HTML page |
| `--check` | every diagnostic on standard output and a summary line at the end |
| `--json` | every diagnostic and the summary as JSON on standard output |
| `--complete <line:column>` | the names that fit at this position of an unfinished program |
| `--hover <line:column>` | the kind and type and declaration of the name at this position |
| `-h` or `--help` | the list of options |

The `--json` option cannot be used together with `--tokens` or `--ast` or `--typed-ast` or `--ansi` or `--html -` because those also print to standard output and the result would not be valid JSON. Together with `--symbols` it writes the symbol table and the diagnostics in one JSON object.

| exit status | meaning |
|---|---|
| 0 | the file has no errors even if it has warnings or infos or the option was `--complete` or `--hover` |
| 1 | the file has at least one error |
| 2 | the command line is wrong or a file cannot be read or written or the position is outside the file |

To see the token stream that the lexer produces for a source file run this command.

```bash
./build/bminor --tokens examples/valid/factorial.bminor
```

Every token is printed with its file name and line and column. Lexical errors are printed to standard error and the program keeps scanning after each one.

To see the abstract syntax tree that the parser builds run this command.

```bash
./build/bminor --ast examples/valid/factorial.bminor
```

Each node is printed with its fields and its line and column. Every node also has a type field. The type checker of phase 2 fills it but `--ast` still prints null there because it shows the tree as the parser built it. The option `--typed-ast` shows the types. Syntax errors are printed to standard error in the same format as lexical errors. The program exits with status 0 when the file has no errors and with status 1 when it has any lexical or syntax or semantic error.

The parser does not stop at the first syntax error. It uses panic mode recovery so every independent error in the file is reported and the tree still holds the parts that were parsed correctly. This example has five different mistakes and all of them are reported in one run.

```bash
./build/bminor examples/invalid/syntax_recovery.bminor
```

## Diagnostics

Every message of the compiler is a diagnostic with a severity and a phase and a stable code and the file and line and column and length of the code it points at. The severity is error or warning or info and only errors change the exit status. The phase is lexical or syntax or semantic. The code is a short name that never changes even if the wording of the message changes so tools and tests can rely on it.

| label | severity | phase |
|---|---|---|
| lexical error | error | lexical |
| syntax error | error | syntax |
| semantic error | error | semantic |
| semantic warning | warning | semantic |
| semantic info | info | semantic |

| code | phase | when it is reported |
|---|---|---|
| `unrecognized-character` | lexical | a character that is not part of B-Minor |
| `unterminated-string` | lexical | a string literal that reaches the end of the line |
| `unterminated-char` | lexical | a character literal that reaches the end of the line |
| `empty-char` | lexical | a character literal with nothing inside |
| `multi-char-literal` | lexical | a character literal with more than one character |
| `non-ascii-char` | lexical | a character literal that holds a character outside ASCII |
| `unterminated-comment` | lexical | a block comment that is never closed |
| `integer-out-of-range` | lexical | an integer literal that does not fit in 64 bits |
| `identifier-too-long` | lexical | a name longer than 256 characters |
| `string-too-long` | lexical | a string literal longer than 256 characters |
| `missing-delimiter` | syntax | a missing `)` or `]` or `}` or `;` |
| `unexpected-token` | syntax | any other token that does not fit the grammar |
| `invalid-assignment-target` | syntax | the left side of `=` is not a variable or an array element |
| `invalid-increment-target` | syntax | `++` or `--` on something that is not a variable or an array element |
| `invalid-call-target` | syntax | a call on something that is not a function name |
| `nested-function` | syntax | a function definition inside a block |
| `else-without-if` | syntax | an `else` that has no `if` before it |
| `unsupported-while` | syntax | a while loop which B-Minor does not have |
| `nesting-too-deep` | syntax | blocks or parentheses nested deeper than 500 levels |
| `expression-too-long` | syntax | an operator chain longer than 500 operators |
| `duplicate-declaration` | semantic | a name declared twice in the same scope or a function defined twice |
| `conflicting-declaration` | semantic | a function whose definition or prototype does not match an earlier one |
| `undefined-symbol` | semantic | a name that is not declared or a global variable used above its declaration |
| `invalid-operand-type` | semantic | an operator that is used on values of the wrong type |
| `assignment-type-mismatch` | semantic | an assigned or initial value whose type is not the type of the variable |
| `array-assignment` | semantic | an assignment to a whole array |
| `wrong-argument-count` | semantic | a call with too many or too few arguments |
| `argument-type-mismatch` | semantic | an argument whose type is not the type of the parameter |
| `return-type-mismatch` | semantic | a returned value that does not fit the return type of the function or a missing one |
| `not-a-function` | semantic | a call on a variable or a parameter |
| `function-as-value` | semantic | a function name that is used without calling it |
| `not-an-array` | semantic | an index on something that is not an array |
| `invalid-index-type` | semantic | an array index that is not an integer |
| `condition-not-boolean` | semantic | a condition of if or for that is not boolean |
| `invalid-print-type` | semantic | a print of an array or of a call that returns void |
| `invalid-type` | semantic | a variable or parameter of type void or a function that returns an array |
| `invalid-array-size` | semantic | an array size that is missing or is not a positive integer literal |
| `invalid-initializer` | semantic | a brace list for a simple variable or anything else for an array |
| `too-many-initializers` | semantic | a brace list with more values than the size of the array |
| `non-constant-initializer` | semantic | an initial value of a global variable that is not a constant |
| `invalid-main` | semantic | a `main` that is not a function returning integer |
| `shadowed-symbol` | semantic | a warning for a local name that hides a parameter or a global or a name of an outer block |
| `uninitialized-variable` | semantic | a warning for a local variable that is read before it is given a value |
| `unused-variable` | semantic | an info for a local or global variable that is never read |

With `--check` the diagnostics are printed in source order with the source line and a caret under the code and the last line counts them.

```bash
./build/bminor --check examples/invalid/missing_tokens.bminor
```

```
examples/invalid/missing_tokens.bminor:3:13: syntax error: expected ']' to close the array size but found keyword 'integer'
 3 | z: array [3 integer;
   |             ^~~~~~~
summary: 7 errors, 0 warnings, 0 infos
```

With `--json` the same diagnostics are written as one JSON object. Each diagnostic has the fields `severity` and `phase` and `code` and `message` and `file` and `line` and `column` and `length`. Lines and columns start at 1 and the length counts the characters that the caret line underlines.

```bash
./build/bminor --json examples/invalid/missing_tokens.bminor
```

```json
{
  "file": "examples/invalid/missing_tokens.bminor",
  "diagnostics": [
    {
      "severity": "error",
      "phase": "syntax",
      "code": "missing-delimiter",
      "message": "expected ']' to close the array size but found keyword 'integer'",
      "file": "examples/invalid/missing_tokens.bminor",
      "line": 3,
      "column": 13,
      "length": 7
    }
  ],
  "summary": {
    "errors": 7,
    "warnings": 0,
    "infos": 0
  }
}
```

Both examples above are cut down to one diagnostic. The full outputs are in examples/output.

## Symbol table

The symbol table is built from the tree after parsing. It follows the design in chapter 7 of the course book where the table is a stack of hash tables and every scope is one hash table. The table keeps the whole tree of scopes after the analysis so later steps like completion and hover can ask which names are visible at a position in the file.

| scope kind | what opens it |
|---|---|
| Global Scope | the whole program |
| Function Scope | the body of a function and its parameters live here |
| Block Scope | a block inside a function and the branches of if and the body of for |

Each symbol keeps its name and kind and type and the scope it belongs to and the place where it is declared. A function also keeps the place of its prototype and whether it has a body. The type of a function is its signature such as `(integer, integer) -> integer`. The list of references and the flags for initialized and used are also part of every symbol and are filled by the later passes.

The analysis runs in two passes as the project spec suggests. The first pass is the declaration scan. It walks only the top level of the program and puts every global variable and every prototype and every function definition in the global scope before any body is visited. This is what lets a function call another function that is defined further down in the file. The scan also finds the errors that only need the global names.

| case | result |
|---|---|
| a prototype and later a definition with the same type | one symbol that remembers both places |
| more prototypes of the same function | allowed |
| two definitions of one function | `duplicate-declaration` |
| two globals with the same name | `duplicate-declaration` |
| a definition that does not match its prototype | `conflicting-declaration` |
| a prototype inside a body that does not match the function of that name outside | `conflicting-declaration` |

```bash
./build/bminor --check examples/invalid/duplicate_declarations.bminor
```

The second pass is the resolution pass. It walks the body of every function in source order the same way as the resolve functions in the book. A function body opens a function scope named after the function and its parameters are bound there first. The branches of if and the body of for and every inner block open a block scope. A local variable is bound after its initializer is resolved so in `x: integer = x + 1;` the `x` on the right side means an outer `x`. Every scope remembers where it starts and ends in the file and a body that is not closed reaches the end of the file.

Every name that is used is looked up from the innermost scope outwards. When it is found the tree node is linked to the symbol and the place is added to the references of the symbol.

| case | result |
|---|---|
| a name that is not declared anywhere | `undefined-symbol` |
| a global variable used in a line above its declaration | `undefined-symbol` |
| a call to a function that is defined further down | allowed |
| a local or parameter declared twice in one scope | `duplicate-declaration` |
| a local with the same name as a parameter | `duplicate-declaration` because both live in the function scope |
| a local that hides a parameter or a global or a name of an outer block | `shadowed-symbol` warning |
| the same name in two blocks next to each other | allowed |

A name that is not declared is reported only once in each function like gcc does so one mistake does not print a long list of errors.

```bash
./build/bminor --check examples/invalid/undefined_names.bminor
./build/bminor --check examples/valid/scopes.bminor
```

After the names are resolved the usage checker walks the bodies once more in source order. Reading a variable marks it as used and assigning to it marks it as initialized. A variable that is read first keeps `is_initialized` as false even when it gets a value later. The body of a for loop is visited before its step because it also runs before it. A local variable that is read before it is given a value gets the `uninitialized-variable` warning and a variable that is never read gets the `unused-variable` info. Both messages are left out when the file has lexical or syntax errors because the parser may have dropped the statements that use the variable.

The option `--symbols` prints the whole table. The scopes are indented like the first sample of the spec and the labels and the list of resolved names follow the second sample.

```bash
./build/bminor --symbols examples/valid/factorial.bminor
```

```
Global Scope
  [function]  'factorial' : (integer) -> integer  defined at 1:1
  Function Scope [factorial]
    [param]     'n' : integer  defined at 1:31  initialized, used
    -- References resolved in Pass 2 --
    use  'n'         at 2:9   -> resolves to [param] defined at 1:31
    use  'n'         at 3:12  -> resolves to [param] defined at 1:31
    call 'factorial' at 3:16  -> resolves to [function] defined at 1:1
    use  'n'         at 3:26  -> resolves to [param] defined at 1:31
    Block Scope [if-true branch]
      (no new declarations)
```

With `--symbols --json` the same table is written as JSON. Each scope has its title and level and symbols and children and each symbol has the fields that the spec asks for. These are `name` and `kind` and `type` and `scope` and `definition_loc` and `references` and `signature` and `is_initialized` and `is_used`. We added `prototype_loc` for the place of the prototype. A field that does not apply is null.

```bash
./build/bminor --symbols --json examples/valid/factorial.bminor
```

The analysis runs for every command so semantic errors are printed together with lexical and syntax errors and they also show up in the highlighted outputs. It still runs when the file has syntax errors because completion has to work on code that is not finished yet. Parts of the tree that the parser could not build get the error type so they do not cause more errors.

## Type checking

The type checker runs after the names are resolved. It walks the tree from the leaves up like the typecheck functions in chapter 7 of the course book. Every expression gets a type and the type is stored in the type field of its node so later steps can read it. B-Minor has no implicit conversions so two types either are equal or the program is wrong.

| expression | operands | result |
|---|---|---|
| `+` `-` `*` `/` `%` `^` | two integers | integer |
| `<` `<=` `>` `>=` | two integers | boolean |
| `==` `!=` | two values of the same type which is integer or boolean or char or string | boolean |
| `&&` `\|\|` | two booleans | boolean |
| unary `-` | an integer | integer |
| `!` | a boolean | boolean |
| `++` `--` | an integer variable or array element | integer |
| `=` | a value with exactly the type of the left side | the type of the left side |
| `a[i]` | an array and an integer index | the element type |
| `f(x)` | the same number of arguments and the same types as the parameters | the return type |

The checker also looks at the statements and the declarations. The condition of if and for has to be boolean. A return has to give a value of the return type of its function. A variable cannot be void and an array variable needs a size. A brace list is checked element by element against the type of the array even when the lists are nested.

A wrong expression gets a special error type. Any check that meets the error type stays silent so one mistake gives one message and the checker still goes on to the rest of the file. A name that could not be resolved also has the error type for the same reason. When the header of a function has a syntax error its calls are not checked because the parser may have lost some types. A variable or parameter whose own declaration has a syntax error stays in the table so its later uses do not cause more errors.

```bash
./build/bminor --check examples/invalid/type_errors.bminor
```

```
examples/invalid/type_errors.bminor:26:16: semantic error: argument 2 of 'add' must be integer but is string
 26 |     y = add(1, "two");
    |                ^~~~~
```

This is one message of the output. The full output is in examples/output.

The option `--typed-ast` prints the tree again after the analysis with the types that the checker wrote into it. Every expression and every declaration has a type there and the nodes without a type such as statements leave the field out. A call also shows the name of its function as a child so the signature that the arguments were compared with can be seen. A wrong expression has the type `<error>`.

```bash
./build/bminor --typed-ast examples/valid/factorial.bminor
```

These are the lines for `n * factorial(n - 1)` in that output.

```
value: BinaryExpr(op='*', loc=3:12, type=integer)
  left: Identifier(name='n', loc=3:12, type=integer)
  right: CallExpr(callee='factorial', loc=3:16, type=integer)
    callee: Identifier(name='factorial', loc=3:16, type=(integer) -> integer)
    args[0]: BinaryExpr(op='-', loc=3:26, type=integer)
      left: Identifier(name='n', loc=3:26, type=integer)
      right: IntLiteral(value=1, loc=3:30, type=integer)
```

## Code completion

The option `--complete` takes a line and a column and prints the names that can be written there. The cursor is in front of the character at that column so for `res` in columns 4 to 6 the end of the word is column 7. This is the example of the spec.

```bash
./build/bminor --complete 3:7 examples/completion/sum.bminor
```

```
cursor: examples/completion/sum.bminor:3:7
context: statement
prefix: 'res'

Label   Kind      Detail
result  Variable  integer
```

The work is done in three steps.

The first step finds the context. It reads the tokens in front of the cursor and keeps a stack of the open braces and parentheses and brackets. The top of the stack and the last token tell what the grammar allows next. A word that touches the cursor is the prefix.

| context | where | what is offered |
|---|---|---|
| statement | after `;` or a brace or a header of if and for | every visible symbol |
| expression | after an operator or `=` or `return` or `print` or an open bracket | every visible symbol with the expected type first |
| argument | inside the argument list of a call | every visible symbol with the type of that parameter first |
| type | after `:` or `function` or the size of an array | the types that are allowed there |
| none | inside a comment or a string or where a new name is written or after a complete value | nothing |

The second step asks the symbol table. It starts at the innermost scope that holds the cursor and goes outwards. A local appears only below its own declaration and a hidden name appears once with the type of the inner symbol. So a name that is out of scope can never be offered.

The third step filters and sorts. Only names that start with the prefix stay. When there is none the prefix is matched loosely so `cnt` finds `count` and upper and lower case are the same. Then the names whose type is the expected type come first and arrays that hold such elements come next and functions without a value come last. Names of the same rank are listed from the inner scope outwards. The other names are not removed because `names[0]` or `size > 1` can still have the right type.

```bash
./build/bminor --complete 26:10 examples/completion/report.bminor
./build/bminor --complete 26:10 --json examples/completion/report.bminor
```

The program does not have to be complete. The parser recovers from the unfinished statement as in phase 1 and the scopes around it are still built. The errors of the unfinished file are not printed with this option and the exit status is 0. With `--json` every item also has the field `matches_expected_type`.

## Symbol information

The option `--hover` takes a line and a column and prints what the symbol table knows about the name at that position. The position can be anywhere inside the name or right after it. This is what an editor shows when the mouse stays on a name.

```bash
./build/bminor --hover 15:21 examples/valid/scopes.bminor
```

```
cursor: examples/valid/scopes.bminor:15:21

name: report
kind: function
type: (integer) -> void
signature: report: function void (value: integer)
scope: Global Scope
declared at: examples/valid/scopes.bminor:22:1
prototype at: examples/valid/scopes.bminor:3:1
```

The name is not searched again in the table. The name resolution already linked every use and every declaration in the tree to its symbol so hover finds the node at the position and follows that link. This is why the answer is always the declaration that the name really refers to even when the same name exists in several scopes. In the sample above `square` is the function in line 10 and the local variable in line 15.

```bash
./build/bminor --hover 10:12 examples/valid/scopes.bminor
./build/bminor --hover 15:28 examples/valid/scopes.bminor
```

A name without a symbol says so. This happens for a name that is not declared and for a second declaration that was reported as an error and for the parameters of a prototype because they belong to no scope. With `--json` the symbol has the same fields as in the output of `--symbols --json` and it is null when there is nothing to show. The errors of the file are not printed with this option and the exit status is 0.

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

The examples folder has three groups of sample programs. The files in examples/valid are correct B-Minor programs that together use every part of the language. The files in examples/invalid have lexical and syntax and semantic errors on purpose so they show the error messages and the recovery of the lexer and the parser and the checks of the analysis. The files in examples/completion are unfinished programs and cases.txt there lists the cursor positions that are tested. The file examples/hover/cases.txt does the same for hover and uses the programs of the other folders.

| file | what it shows |
|---|---|
| valid/factorial.bminor | the example from the project spec |
| valid/arrays.bminor | arrays and nested initializers and loops and indexing |
| valid/strings_and_chars.bminor | string and character literals with every escape |
| valid/scopes.bminor | function names and variables with the same name in different scopes |
| valid/usage.bminor | a correct program with a variable that is read too early and variables that are never read |
| valid/operators.bminor | every operator and the precedence levels and comments |
| invalid/lexer_recovery.bminor | the lexer example from the project spec |
| invalid/lexical_errors.bminor | every kind of lexical error |
| invalid/missing_tokens.bminor | missing separators and brackets |
| invalid/statements.bminor | wrong statements like while and nested functions |
| invalid/syntax_recovery.bminor | several independent syntax errors in one file |
| invalid/duplicate_declarations.bminor | global names declared twice and a definition and a local prototype that do not match |
| invalid/undefined_names.bminor | names that are not declared and a global used above its declaration and a local used outside its block |
| invalid/type_errors.bminor | every kind of type error in one file |

The folder examples/output holds the output of the compiler for every sample. For each program there is the token stream in a tokens file and the error messages with the exit status in an errors file and the tree in an ast file and the tree with types in a typed file and the symbol table in a symbols file. The highlighted source is in an ansi file and in an html file. The folder examples/output/completion has the suggestions for every position in cases.txt and examples/output/hover has the symbol information in the same way. The output of `--check` is in a check file and the output of `--json` is in a json file. The ansi files can be shown with cat in a terminal and the html files can be opened in a browser.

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

## Assumptions of phase 2

The spec and the book do not settle every detail. Where they are silent we followed C or the book and wrote the choice down here.

| topic | our choice |
|---|---|
| forward calls | a function can be called before its definition even without a prototype as in figure 2 of the spec |
| prototypes | a function can have any number of prototypes but every prototype and the definition must have the same type |
| array types | two array types are the same when their element types are the same so an `array []` parameter accepts an array of any size |
| scopes | parameters live in the function scope as in C and every branch of if and every body of for gets its own block scope even without braces |
| use before declaration | a global variable can be used only below its declaration while functions can be used anywhere |
| use before initialization | only local variables of a simple type are checked because globals start at zero and arrays are filled one element at a time |
| unused variables | locals and globals are reported while parameters and functions are not and a variable that is only assigned counts as never read |
| equality | `==` and `!=` work on strings too as in the book but not on arrays or void |
| arrays | a whole array cannot be assigned and an array can only be initialized with a brace list that may be shorter than the array |
| array sizes | the size of an array variable is a positive integer literal and only a parameter can leave it out |
| global values | the initial value of a global is a literal or a minus sign before an integer literal as in C |
| functions | a function name can only be called and a function cannot return an array |
| print | integer and boolean and char and string values can be printed |
| main | when a program has `main` it must be a function that returns integer and a file without `main` is accepted |
| completion at global level | nothing is offered for a new name or for the initial value of a global because that value has to be a constant |
| shadowing | hiding a name is allowed and gives a warning. A local prototype inside a body is declared in that block like any other name and must have the type of the function it hides |

## Known limitations of phase 2

| topic | limitation |
|---|---|
| use before initialization | the check follows the order of the source and not the paths of the program so a value that is given in only one branch of an if is accepted |
| missing return | a function that can reach its end without a return is accepted because the paths of the program are not followed |
| names after a mistake | a declaration without its `:` is dropped so its name is not known later and a name inside a broken statement has no symbol for hover |
| values | only types are checked so an index outside the array or a division by zero is not found |

## Documentation

| file | contents |
|---|---|
| docs/grammar.ebnf | the grammar of the parser in EBNF |
| docs/grammar.md | the design of the grammar and the FIRST and FOLLOW sets and the error recovery |
| docs/phase1-document.pdf | the technical document of phase 1 in Persian |
| docs/phase2-document.pdf | the technical document of phase 2 in Persian |

The document of phase 1 explains the requirements of the project and my own assumptions in separate sections. It then covers the lexer and the grammar and the parser and the error recovery and the tree and the highlighter and the tests. The document of phase 2 explains our own decisions and the architecture and then covers the symbol table and the type checker and the diagnostics and the completion and the hover and the tests and the known limitations.

## Project structure

| path | contents |
|---|---|
| src/common | source files and locations and the diagnostic engine and the JSON writer |
| src/lexer | tokens and the lexer and the token stream printer |
| src/parser | the recursive descent parser and its error recovery |
| src/ast | the tree nodes and the visitors and the tree printer |
| src/semantic | the types and the symbol table and the passes of the analysis and the type checker |
| src/intellisense | the completion context and the completion engine and hover and their output |
| src/highlight | token roles and the ANSI and HTML renderers |
| src/driver | the command line and the main function |
| tests | the test framework and the unit tests and the golden script |
| examples | sample programs and their generated outputs |
| docs | the grammar and the Persian technical documents |

## Testing

The unit tests use a small test framework that lives in the tests folder so the project needs no outside library. This command builds the tests and runs all of them from the repository root.

```bash
make test
```

The test program can also run a subset of the tests. Each argument is matched against the suite and test names and a test runs when any argument appears in its name.

```bash
./build/bminor_tests lexer
```

The unit tests also include a robustness suite. It builds hundreds of random token sequences and random byte strings and correct programs with random edits from fixed seeds. For each input it checks that nothing crashes and that the tokens cover the source and that both highlighted outputs give back the exact source text. It also runs the whole analysis and completion and hover on every input and checks that completion offers only visible names and that hover shows a symbol with the same name.

The golden test runs the compiler on every sample program and compares each output with the saved file in examples/output. It also checks that valid samples exit with status 0 and invalid samples exit with status 1. The positions in examples/completion/cases.txt and examples/hover/cases.txt are checked in the same run.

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
