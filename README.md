# Compiler 321411

Version 0.7.0
Individual number 92

C++20 / CMake / Visual Studio / Electron

## Requirements

- Visual Studio with C++ development tools
- CMake
- Node.js LTS with npm

Qt is not required.

## Build the compiler

Open the project folder in Visual Studio.
Build the compiler.exe target.

CMake automatically copies the executable to gui/bin.

Alternatively:

cmake -S . -B build
cmake --build build --config Debug

## Start the GUI

From the project directory:

powershell -ExecutionPolicy Bypass -File start-gui.ps1

The first launch installs Electron.

Alternatively:

cd gui
npm.cmd install
npm.cmd start

## Keyboard shortcuts

F5 - Execute
F6 - Analyze
Ctrl+S - Save

## Tests

ctest --test-dir build -C Debug --output-on-failure

Existing test suites:

- Lexer: 28 tests
- Parser: 62 tests
- Semantic analyzer: 56 tests
- POLIZ generator: 41 tests
- Interpreter: 63 tests

## Implemented

- Complete compiler pipeline
- Stack-based interpreter
- Electron graphical interface
- Source editor
- Compiler tables
- Built-in examples
- Runtime diagnostics

## Pending

- Structured compiler API / JSON protocol
- Syntax highlighting
- GoogleTest integration
- Automated GUI tests
- Standalone application packaging
- Final verification against coursework sources
- Final documentation