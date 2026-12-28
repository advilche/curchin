# Curchin Grammar Specification

### Version: 0.1
### Status: in Development 
### Language: Subset of Cloud

### Overview

CUrchin implements a complier for a subset of C. The current implementation focuses on lexical analysis, recursive descent parsing, and abstract syntax tree construction.

---

##  1. Grammar notation

| Symbol | Meaning |
|----------|--------|
| `=` | Production definition |
| `;` | End of production |
| `|` | alternative |
| "..." | Terminal Symbol |
| `[ ... ]` | Optional occurences |
| `{ ... }` | Zero or more occurencess |
| `( ... )` | Grouping |

## 2. Lexical Grammar

```ebnf
letter = "a" | "b" | "c" | "d" | "e" | "f" | "g"
       | "h" | "i" | "j" | "k" | "l" | "m" | "n"
       | "o" | "p" | "q" | "r" | "s" | "t" | "u"
       | "v" | "w" | "x" | "y" | "z"
       | "A" | "B" | "C" | "D" | "E" | "F" | "G"
       | "H" | "I" | "J" | "K" | "L" | "M" | "N"
       | "O" | "P" | "Q" | "R" | "S" | "T" | "U"
       | "V" | "W" | "X" | "Y" | "Z" ;

digit = "0" | "1" | "2" | "3" | "4"
      | "5" | "6" | "7" | "8" | "9" ;

identifier = letter, { letter } ;

integer_literal = digit, { digit } ;

keyword = "int" | "void" | "return" ;

operator = "+" | "-" ;

punctuator = "(" | ")" | "{"
           | "}" | "[" | "]" | ";" ;
```

The comma denotes concatenation. Reserved keywords take priority over identifiers when the complete lexeme matches a keyword.

## 3. Syntactic Grammar

Current baseline

```ebnf
program = function, EOF ;

function = "int", identifier, "(", "void", ")",
           "{", statement, "}" ;

statement = return_statement ;

return_statement = "return", expression, ";" ;

expression = integer_literal ;
```

Binary expressions

```ebnf
expression = integer_literal,
             { binary_operator, integer_literal } ;

binary_operator = "+" | "-" ;
```

`+` and `-` can be chained. They have equal precedence and are left associative,
so `10 - 5 - 2` means `(10 - 5) - 2`.

## 4. Supported examples

Integer return value

```c
int main(void){
  return 21;
}
```

Expected AST:
```Plain text
Function: main
  Return
    Integer: 21
```

Integer Addition

```C
int main(void) {
  return 21 + 2;
}
```

Expected AST:
```Plain text
Function: main
  Return
    Binary: plus
      Integer: 21
      Integer: 2
```

Integer Subtraction

```C
int main(void) {
  return 21 - 2;
}
```

Expected AST:
```Plain text
Function: main
  Return
    Binary: minus
      Integer: 21
      Integer: 2
```

Chained operators

```C
int main(void) {
  return 10 - 5 + 2;
}
```

Expected AST:
```Plain text
Function: main
  Return
    Binary: plus
      Binary: minus
        Integer: 10
        Integer: 5
      Integer: 2
```

## 5. Defined Token Types

In Lexhelper.c

## 6 Defined AST Node Types

In ParserHelper.C

## 7 Current limitations

The current grammar does not yet specify:
- precedence between different operator levels (there is only one so far)
- parenthesized arithmetic expressions
- unary expressions
- variable declarations
- assignment expressions
- conditional statements
- multiple statements per function 
- function parameters
- multiple funciton definitions
