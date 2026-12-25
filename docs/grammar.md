# B-Minor Grammar

This file explains the grammar that my parser follows. The grammar itself is in [grammar.ebnf](grammar.ebnf) and every parsing function in the parser matches one rule of it.

## Notation

The grammar uses the EBNF notation from the EBNF appendix of the course material. Each rule has its name on the left and the arrow ⇐ after it. Square brackets mark an optional part and curly braces mark a part that can repeat zero or more times. A vertical bar separates alternatives and plain parentheses only group things together. Symbols in single quotes are exact keywords or operators and names in capital letters are token classes that come from the lexer.

| token class | meaning |
|---|---|
| `IDENT` | an identifier that is not a keyword |
| `INTEGER_LITERAL` | a decimal integer without a sign |
| `CHAR_LITERAL` | a character literal such as `'a'` or `'\n'` |
| `STRING_LITERAL` | a string literal such as `"hello\n"` |
| `EOF` | the end of the input |

Comments and whitespace never reach the parser so they do not appear in the grammar.

## The grammar

```
program            ⇐ { declaration } EOF

declaration        ⇐ IDENT ':' ( function_header ( '=' block | ';' ) | variable_tail )
local_declaration  ⇐ IDENT ':' ( function_header ';' | variable_tail )
function_header    ⇐ 'function' type '(' [ param_list ] ')'
variable_tail      ⇐ type [ '=' initializer ] ';'
param_list         ⇐ param { ',' param }
param              ⇐ IDENT ':' type

type               ⇐ 'integer' | 'boolean' | 'char' | 'string' | 'void'
                   | 'array' '[' [ expression ] ']' type

initializer        ⇐ expression
                   | '{' initializer { ',' initializer } '}'

block              ⇐ '{' { statement } '}'

statement          ⇐ local_declaration
                   | block
                   | 'if' '(' expression ')' statement [ 'else' statement ]
                   | 'for' '(' [ expression ] ';' [ expression ] ';' [ expression ] ')' statement
                   | 'print' [ expression_list ] ';'
                   | 'return' [ expression ] ';'
                   | expression ';'

expression_list    ⇐ expression { ',' expression }

expression         ⇐ assignment
assignment         ⇐ logical_or [ '=' assignment ]
logical_or         ⇐ logical_and { '||' logical_and }
logical_and        ⇐ equality { '&&' equality }
equality           ⇐ relational { ( '==' | '!=' ) relational }
relational         ⇐ additive { ( '<' | '<=' | '>' | '>=' ) additive }
additive           ⇐ term { ( '+' | '-' ) term }
term               ⇐ power { ( '*' | '/' | '%' ) power }
power              ⇐ unary [ '^' power ]
unary              ⇐ ( '-' | '!' ) unary
                   | postfix
postfix            ⇐ primary { '[' expression ']' | '(' [ expression_list ] ')' | '++' | '--' }
primary            ⇐ IDENT
                   | INTEGER_LITERAL
                   | CHAR_LITERAL
                   | STRING_LITERAL
                   | 'true'
                   | 'false'
                   | '(' expression ')'
```

## How I designed the grammar

### Precedence and associativity

Every precedence level has its own rule. The table is written from the strongest binding to the weakest one and a rule calls the rule of the next stronger level for its operands. So the deeper a rule sits in the chain of calls the tighter its operator binds.

| level | operators | rule | associativity |
|---|---|---|---|
| 1 | `[ ]` and `( )` for calls and postfix `++` and `--` | `postfix` | left |
| 2 | unary `-` and `!` | `unary` | right |
| 3 | `^` | `power` | right |
| 4 | `*` `/` `%` | `term` | left |
| 5 | `+` `-` | `additive` | left |
| 6 | `<` `<=` `>` `>=` | `relational` | left |
| 7 | `==` `!=` | `equality` | left |
| 8 | `&&` | `logical_and` | left |
| 9 | `\|\|` | `logical_or` | left |
| 10 | `=` | `assignment` | right |

Appendix B of the course book and the B-Minor slides say that the operators of B-Minor have the same meaning and the same level of precedence as in C. Their table puts all six comparisons on one row and both logical operators on one row. In phase 1 I read every row as one level. In phase 2 we fixed this so every operator that C also has gets exactly its C level. So `a || b && c` is read as `a || (b && c)` and `a == b < c` is read as `a == (b < c)`. Postfix `++` and `--` are on the same level as calls and indexing as in C so `a++[i]` is read as `(a++)[i]`.

C has no `^` operator so it keeps the place it had in phase 1. It is right associative and unary minus is stronger than it so `-2 ^ 2` is read as `(-2) ^ 2`.

### Removing left recursion

The natural rule for a left associative level is `additive ⇐ additive '+' term | term` and it is left recursive. A recursive descent function for it would call itself again before reading any token and never stop. I rewrote every left associative level with a repetition such as `additive ⇐ term { ( '+' | '-' ) term }`. Inside the loop the parser makes the tree built so far the left child of the new operator node so the result is still left associative.

The right associative levels `power` and `assignment` use right recursion with an optional tail. Right recursion is no problem for a top down parser and it gives the right shape of the tree directly.

### Common prefixes

Variable declarations and function declarations both start with `IDENT ':'`. The grammar writes this prefix once and the choice is made after the colon. If the next token is `function` the rule continues with a function header and otherwise it continues with a variable type. In the same way `assignment` reads a full `logical_or` expression first and only then looks for `=` so there is no common prefix to factor out.

### Declarations at the top level and inside blocks

A function with a body can only be defined at the top level of the program. Inside a block a statement can declare a variable or give a function prototype but it cannot define a function body. That is why there are two rules called `declaration` and `local_declaration`. When the parser finds `=` after a function header inside a block it reports that function definitions cannot be nested.

### Array types and initializers

The size of an array is optional in the grammar because parameters are written as `array [] integer` with no size. Checking that an array variable really has a size and that the size is a constant is a semantic check for phase 2. Brace initializers can only appear after `=` in a declaration and they can be nested for arrays of arrays.

### The while keyword

B-Minor has no while loop but `while` is still a reserved word. It is not part of the grammar. When the parser sees it at the start of a statement it reports a clear syntax error that says B-Minor uses `for` loops.

### Checks done right after parsing a construct

Three rules accept more than the language allows because an LL(1) parser cannot know the role of an expression before it has read it. The parser checks these right after it builds the node and reports a syntax error if they fail.

| construct | what is checked |
|---|---|
| `assignment` | the left side of `=` must be a name or an array element |
| `postfix` | the operand of `++` or `--` must be a name or an array element |
| `postfix` | only a function name can be called |

Everything about types such as matching operand types and return types and declared names belongs to the semantic phase.

## FIRST and FOLLOW sets

To compute the sets every option and every repetition is rewritten as a helper rule with an empty alternative. The table shows the sets of the named rules only. The symbol `$` stands for the end of input after `EOF`. A rule is nullable when it can derive the empty string and no rule of this grammar is nullable.

| nonterminal | FIRST | FOLLOW |
|---|---|---|
| `program` | `EOF IDENT` | `$` |
| `declaration` | `IDENT` | `EOF IDENT` |
| `local_declaration` | `IDENT` | `! ( - else false for if print return true { } CHAR_LITERAL IDENT INTEGER_LITERAL STRING_LITERAL` |
| `function_header` | `function` | `; =` |
| `variable_tail` | `array boolean char integer string void` | `! ( - else false for if print return true { } CHAR_LITERAL EOF IDENT INTEGER_LITERAL STRING_LITERAL` |
| `param_list` | `IDENT` | `)` |
| `param` | `IDENT` | `) ,` |
| `type` | `array boolean char integer string void` | `( ) , ; =` |
| `initializer` | `! ( - false true { CHAR_LITERAL IDENT INTEGER_LITERAL STRING_LITERAL` | `, ; }` |
| `block` | `{` | `! ( - else false for if print return true { } CHAR_LITERAL EOF IDENT INTEGER_LITERAL STRING_LITERAL` |
| `statement` | `! ( - false for if print return true { CHAR_LITERAL IDENT INTEGER_LITERAL STRING_LITERAL` | `! ( - else false for if print return true { } CHAR_LITERAL IDENT INTEGER_LITERAL STRING_LITERAL` |
| `expression_list` | `! ( - false true CHAR_LITERAL IDENT INTEGER_LITERAL STRING_LITERAL` | `) ;` |
| `expression` | `! ( - false true CHAR_LITERAL IDENT INTEGER_LITERAL STRING_LITERAL` | `) , ; ] }` |
| `assignment` | `! ( - false true CHAR_LITERAL IDENT INTEGER_LITERAL STRING_LITERAL` | `) , ; ] }` |
| `logical_or` | `! ( - false true CHAR_LITERAL IDENT INTEGER_LITERAL STRING_LITERAL` | `) , ; = ] }` |
| `logical_and` | `! ( - false true CHAR_LITERAL IDENT INTEGER_LITERAL STRING_LITERAL` | `) , ; = ] \|\| }` |
| `equality` | `! ( - false true CHAR_LITERAL IDENT INTEGER_LITERAL STRING_LITERAL` | `&& ) , ; = ] \|\| }` |
| `relational` | `! ( - false true CHAR_LITERAL IDENT INTEGER_LITERAL STRING_LITERAL` | `!= && ) , ; = == ] \|\| }` |
| `additive` | `! ( - false true CHAR_LITERAL IDENT INTEGER_LITERAL STRING_LITERAL` | `!= && ) , ; < <= = == > >= ] \|\| }` |
| `term` | `! ( - false true CHAR_LITERAL IDENT INTEGER_LITERAL STRING_LITERAL` | `!= && ) + , - ; < <= = == > >= ] \|\| }` |
| `power` | `! ( - false true CHAR_LITERAL IDENT INTEGER_LITERAL STRING_LITERAL` | `!= % && ) * + , - / ; < <= = == > >= ] \|\| }` |
| `unary` | `! ( - false true CHAR_LITERAL IDENT INTEGER_LITERAL STRING_LITERAL` | `!= % && ) * + , - / ; < <= = == > >= ] ^ \|\| }` |
| `postfix` | `( false true CHAR_LITERAL IDENT INTEGER_LITERAL STRING_LITERAL` | `!= % && ) * + , - / ; < <= = == > >= ] ^ \|\| }` |
| `primary` | `( false true CHAR_LITERAL IDENT INTEGER_LITERAL STRING_LITERAL` | `!= % && ( ) * + ++ , - -- / ; < <= = == > >= [ ] ^ \|\| }` |

A few entries are worth reading closely. `else` is in FOLLOW of `statement` because an if statement can be the then branch of another if statement. `}` is in FOLLOW of `expression` because of brace initializers like `{1, 2}`. `=` is in FOLLOW of `logical_or` but not in FOLLOW of `assignment` and this is exactly why the optional `= assignment` tail can be decided with one token.

## Lookahead at each decision

The parser decides every choice by looking at the current token. For an alternative the lookahead set is its FIRST set. For an optional part or a repetition the parser takes the part when the token is in its FIRST set and skips it when the token is in FOLLOW of the helper rule. The table lists the decisions that are not a single obvious token.

| rule | decision | take it when the token is | skip it when the token is |
|---|---|---|---|
| `program` | another `declaration` | `IDENT` | `EOF` |
| `declaration` | function or variable | `function` | a type keyword |
| `declaration` | body or prototype | `=` | `;` |
| `function_header` | `[ param_list ]` | `IDENT` | `)` |
| `variable_tail` | `[ '=' initializer ]` | `=` | `;` |
| `type` | `[ expression ]` for the size | FIRST of `expression` | `]` |
| `initializer` | expression or braces | FIRST of `expression` | `{` |
| `block` | another `statement` | FIRST of `statement` | `}` |
| `statement` | `[ 'else' statement ]` | `else` | the rest of FOLLOW of `statement` |
| `statement` | `return [ expression ]` | FIRST of `expression` | `;` |
| `statement` | `print [ expression_list ]` | FIRST of `expression` | `;` |
| `statement` | `for` init and condition | FIRST of `expression` | `;` |
| `statement` | `for` step | FIRST of `expression` | `)` |
| `assignment` | `[ '=' assignment ]` | `=` | `) , ; ] }` |
| `power` | `[ '^' power ]` | `^` | FOLLOW of `power` |
| `postfix` | another index or call or increment | `[` `(` `++` or `--` | FOLLOW of `postfix` |
| `postfix` | `[ expression_list ]` in a call | FIRST of `expression` | `)` |

The statement alternatives are chosen by their first token. `{` starts a block and `if` `for` `print` `return` start their own statements. `IDENT` can start a declaration or an expression and this is one of the two conflicts below.

## LL(1) check and the two conflicts

A grammar is LL(1) when for every rule with alternatives α and β the sets FIRST of α and FIRST of β do not intersect and when β can derive the empty string FIRST of α does not intersect FOLLOW of the rule. I checked this condition at every decision point of the grammar. All of them pass except two.

### A statement that starts with an identifier

Both `local_declaration` and `expression ';'` can start with `IDENT` so one token is not enough. The parser looks at one more token. A declaration always has `:` right after the name and no expression can have `:` after a leading identifier because `:` is not an operator. So the rule is to parse a declaration when the tokens are `IDENT ':'` and an expression otherwise. This is the only place where the parser needs two tokens of lookahead.

### The dangling else

In `if (a) if (b) x = 1; else x = 2;` the `else` could belong to either if. In terms of the sets `else` is in FIRST of the optional else part and also in FOLLOW of `statement`. This is the dangling else ambiguity from the course slides. My parser always takes the else part when it sees `else` so the else is attached to the nearest if that does not have one yet. This is the same rule that C and Java use.

## Error recovery

The parser uses panic mode recovery from the course. When the current token cannot continue the rule being parsed the parser reports one syntax error and throws an internal exception. The exception is caught at the nearest statement inside a block or at the nearest top level declaration. There the parser skips tokens until it reaches a synchronizing token and then it goes on with the next statement or declaration. The tree keeps everything that was parsed before and after the bad part.

### Synchronizing sets

| where the error is caught | the parser skips until | and then |
|---|---|---|
| a statement or a variable declaration inside a block | `;` | it consumes the `;` and starts the next statement |
| a statement or a variable declaration inside a block | `}` `{` `if` `else` `for` `print` `return` `while` or `IDENT ':'` | it stops before the token so it starts the next statement or closes the block |
| a top level declaration | `IDENT ':'` outside any braces that starts a line or comes right after `;` or `}` | it stops before the name and parses a new declaration |
| the header of `if` `for` or `while` or the parameter list of a function | the matching `)` | it consumes the `)` and parses the body as usual |

The statement set comes from FOLLOW of `statement` together with `;` which ends most statements. FOLLOW of `statement` also has `(` `-` `!` and the literals but these tokens often appear in the middle of a broken expression. Stopping at them would start a new statement in the middle of the old one and cause more errors so I left them out. `IDENT` is kept only when `:` follows it because then it can only start a declaration. The top level set is FIRST of `declaration`. The parser counts braces while it skips so the body of a broken function is skipped as a whole and its local declarations are not taken for global ones.

A header is the part of a statement between its parentheses. The parameter list of a function is handled the same way. When the error is inside a header the parser skips to the closing parenthesis and still parses the body. This keeps the statement in the tree so a later `else` still finds its `if` and the errors inside a function body are still found when its parameter list is broken. The skip also stops at `{` `}` and the statement keywords because a missing `)` is common and the body usually starts right there.

A broken declaration keeps its name in the tree. In `x: integer = ;` the name and the type are known when the error is found so the parser drops only the value and adds the declaration without it. When the type itself is broken the declaration stays without a type. In a broken parameter list the parser goes over the tokens it skipped once more and keeps every name that has `:` or a type after it. In phase 1 these declarations were dropped and the semantic analysis of phase 2 then said that every later use of the name is not declared.

### Avoiding cascades

After an error the parser is in panic mode and it does not report new errors until it consumes a token in the normal way. So errors that only follow from the first one are not printed. In `if (a b) x = 1; else y = 2;` only the missing `)` is reported and the if statement still gets both of its branches. If no token is consumed during recovery the parser skips one token so it can never get stuck in a loop.

The parser never sees invalid characters because it removes them from the token list. A syntax error at the token right after an invalid character or right after a malformed literal is almost always caused by that lexical error. In `a & b` the parser would complain about `b` and an unterminated string swallows the `;` at the end of its line. So the parser does not report a syntax error at such a token and the user only sees the lexical error that explains the problem.

### Missing semicolon at the end of a line

A missing `;` is the most common mistake. When the parser expects `;` and the next token is already on a later line it reports the error and goes on as if the `;` was there. So the next line is parsed normally and its own errors are still found. When the missing `;` is in the middle of a line the normal panic mode is used.

### Errors with their own messages

| situation | message |
|---|---|
| a `while` loop | `B-Minor has no while loop, write it as for (; condition ;) instead` |
| `else` with no `if` before it | `'else' without a matching 'if'` |
| `if (c) else` with no then branch | `expected a statement before 'else'` |
| a function body inside a block | `function definitions cannot be nested inside a block` |
| `{` right after a function header | `expected '=' before the body of function 'name'` |
| a block that is still open at the end of the file | `expected '}' to close the block that starts at line:column but found end of file` |
| more than 500 nested levels | `the program is nested too deeply, the limit is 500 levels` |
| more than 500 operators in one chain | `the expression is too long, the limit is 500 operators in one chain` |

For a `while` loop the parser still reads the condition and the body and keeps them in the tree as a for loop with only a condition. This way the rest of the function is checked normally.

The two limits protect the recursive descent functions from running out of stack on very deep input. Real programs never get close to them.
