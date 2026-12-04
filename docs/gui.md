# Graphical interface

Variant: 321411
Individual number: 92
Version: 0.7.0

## Architecture

Electron provides the graphical interface.

The compiler core remains implemented in C++20.
The Electron main process launches compiler.exe
as a child process.

The renderer communicates with the main process
through a restricted preload IPC interface.

No Node.js integration is enabled in the renderer.

## Interface

- Source code editor with line numbers
- Opening and saving source files
- Analysis-only mode
- Program execution mode
- Input data editor
- TW, TL, TN and TI tables
- Token sequence table
- Symbol table
- POLIZ table
- Final variable values
- Diagnostics and execution log
- Built-in examples

## Communication

The source is written into a temporary file.
The compiler receives the source file path as an argument.

Input data is passed through stdin.
Compiler results are received through stdout and stderr.

The GUI currently extracts sections from the console
output. A structured JSON protocol is planned.

Exit codes:

0 - Success
1 - Lexical or source file error
2 - Syntax error
3 - Semantic error
4 - Runtime error

## Protection

- No shell execution
- Restricted IPC interface
- Temporary file cleanup
- Execution timeout: 15 seconds
- Output size limit: 5 MB
- Source and input size limit: 1 MB each

The compiler's existing instruction limit is preserved.

## Limitations

Input values are supplied before execution.
The editor does not yet provide syntax highlighting.
Electron packaging and GUI automated tests are pending.