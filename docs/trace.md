# Execution tracing

Version 0.9.0 records actual POLIZ execution.

Each successful instruction produces a snapshot:

- Step number.
- Instruction address.
- Instruction representation.
- Operand stack after execution.
- Variable memory after execution.
- Last printed value.

The GUI Trace tab displays the recorded history.
Navigation does not execute the program again.

The CLI retains at most 2000 snapshots and
approximately 2 MB of trace text.

The existing execution step limit remains 1000000.

Trace snapshots include internal loop-limit variables.
The question mark denotes uninitialized memory.

Failed instructions are reported by runtime diagnostics.
They do not produce successful trace snapshots.