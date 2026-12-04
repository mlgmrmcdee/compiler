# Semantic analysis

Variant: 321411
Individual number: 92
Version: 0.4.0

## Types

# - Integer
@ - Real
& - Boolean

## Assignment compatibility

Integer <- Integer
Real <- Integer, Real
Boolean <- Boolean

## Operations

plus, min, mult, div:
Numeric operands only.
Result is Real if either operand is Real,
otherwise Integer.

and, or, ~:
Boolean operands only.

EQ, NE:
Numeric pairs or Boolean pairs.
Result is Boolean.

LT, LE, GT, GE:
Numeric operands only.
Result is Boolean.

## Symbol table

Each symbol contains:
- Identifier name
- Declared type
- Definite initialization state

Identifiers are case sensitive.
Duplicate declarations are prohibited.
Declaration must precede use.
Reading an uninitialized variable is prohibited.

## Control flow

If and while conditions must be Boolean.
For counter and upper bound must be Integer.

Initialization after an if statement is guaranteed
only if it was guaranteed before the statement
or is guaranteed in both branches.

Loop bodies may execute zero times.
Initialization inside a loop body alone does not
guarantee initialization after the loop.

## Architecture

This version implements a separate semantic pass
over the validated token sequence without AST.

Expression procedures return their computed type.
The next version should integrate semantic actions
into recursive descent and POLIZ generation.

The initialization analysis is conservative and
does not evaluate constant conditions.

Runtime errors such as division by zero are deferred
to the interpreter.

The operation rules are based on the previously
agreed language model and require final verification
against the original coursework requirements.