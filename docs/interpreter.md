# POLIZ interpreter

Variant: 321411
Individual number: 92
Version: 0.6.0

## Machine components

- Instruction pointer
- POLIZ instruction sequence
- Execution stack
- Variable memory
- Variable type table
- Input and output streams

Stack items distinguish values, variable addresses
and jump labels.

## Execution algorithm

1. Initialize variable memory.
2. Set instruction pointer to zero.
3. Fetch the current instruction.
4. Execute the corresponding stack operation.
5. Advance the instruction pointer or perform a jump.
6. Repeat until HALT or a runtime error.

## Types

Integer: signed 64-bit integer.
Real: double precision floating-point.
Boolean: true or false.

Integer to Real conversion is permitted on assignment.
Other implicit cross-type assignments are prohibited.

Integer division truncates toward zero.
Mixed arithmetic produces a Real result.

## Input and output

READ accepts signed decimal numeric input.
Boolean input accepts true, false, 1 and 0.
Values are separated by whitespace.

WRITE prints each expression on a separate line.

## Runtime diagnostics

- Division by zero
- Integer arithmetic overflow
- Real arithmetic overflow
- Invalid input
- Exhausted input
- Uninitialized variable
- Invalid variable address
- Invalid jump target
- Stack underflow
- Incorrect stack item type
- Execution step limit

The default execution limit is 1,000,000 instructions.

## Control flow

UPL consumes a label and a Boolean condition.
BP consumes a label and changes the instruction pointer.

For loop bounds are evaluated once.
The upper bound is inclusive.
The counter is incremented by one after each iteration.

Logical operations evaluate both operands.

## Example

Source:

{x:#;x as 2 plus 3 mult 4;write(x);}

POLIZ:

&x 2 3 4 mult plus as x WRITE HALT

Stack states (bottom to top):

&x
&x 2
&x 2 3
&x 2 3 4
&x 2 12
&x 14
empty
14
empty

Output:

14

## Limitations

Execution errors identify the POLIZ instruction index.
Source-level runtime error positions are not yet mapped.

Incrementing a for counter beyond the Integer range
produces an overflow error.

The interpreter does not perform optimization.

The final implementation and documentation must be
verified against the original coursework requirements.