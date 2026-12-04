# Syntax analyzer

Variant: 321411
Individual number: 92
Version: 0.3.0

## Method

Recursive descent without AST.

The analyzer consumes tokens produced by the lexer.
Each grammar production has a corresponding procedure.

## Grammar

program ::= "{" {(declaration | operator) ";"} "}"
declaration ::= ID {"," ID} ":" type
type ::= "#" | "@" | "&"
operator ::= simple {separator simple}
separator ::= ":" | NL
simple ::= assignment | if | for | while | read | write
assignment ::= ID "as" expression
if ::= "if" expression "then" operator ["else" operator]
for ::= "for" assignment "to" expression "do" operator
while ::= "while" expression "do" operator
read ::= "read" "(" ID {"," ID} ")"
write ::= "write" "(" expression {"," expression} ")"
expression ::= operand {relation operand}
operand ::= term {addop term}
term ::= factor {mulop factor}
factor ::= ID | number | boolean | "~" factor | "(" expression ")"

## Implementation rules

- TW and TL remain unchanged.
- Declarations are distinguished using two-token lookahead.
- Operator bodies are parsed greedily.
- Else belongs to the nearest unfinished if.
- Newlines inside expressions are prohibited.
- Formatting newlines around statement boundaries are ignored.
- Empty programs are permitted.
- The parser stops at the first syntax error.
- Semantic checks are not performed in this version.

## Sources

- Previously agreed grammar for variant 321411.
- Sample coursework, printed pages 9-12 and 22-23.
- Sample coursework, printed pages 14-15: TW and TL.

The final grammar and parser must also be checked against
the original methodological instructions and Wirth diagrams.