# Educational virtual-machine bytecode

The **Машинный код** tab shows binary encoding of the compiler's POLIZ
instructions. It is bytecode for an educational stack machine, **not**
native x86 or ARM machine code.

## Format v1

An instruction starts with a one-byte opcode. Opcode number = the
zero-based ordinal of mc::OpCode plus 1 (0x01 through 0x17).

- CONST: opcode 0x01, one type byte and payload.
  - Type 0: 8-byte signed int64, little-endian two's complement.
  - Type 1: 8-byte IEEE-754 double, little-endian.
  - Type 2: one Boolean byte (0 false, 1 true).
- ADDR (0x02), LOAD (0x03), LABEL (0x14): unsigned
  32-bit little-endian operand.
- All other operations use only their opcode byte.

Variable operands contain zero-based variable indices; LABEL contains
the *POLIZ instruction index*, not the byte offset. The UI displays
both the POLIZ index and the byte offset. Bytecode is generated only
after successful syntax and semantic analysis.

The .bin export is the concatenation of bytes without a header.
It is for analysis and coursework demonstrations; it is not directly
executable by Windows or a CPU. The existing interpreter continues
to execute POLIZ as before.
