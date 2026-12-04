# Compiler 321411 - Testing

The project uses two complementary test systems.

## Original tests

- lexer_tests
- parser_tests
- semantic_tests
- poliz_tests
- interpreter_tests
- trace_tests

## GoogleTest

compiler_gtests contains additional integration tests.

Each integration test runs the complete pipeline:

Source -> Lexer -> Parser -> Semantic analysis
       -> POLIZ generation -> Interpreter

Tests verify output, error stages, table contents,
number systems, control flow, runtime safety,
and execution trace consistency.

GoogleTest is fetched by CMake at configuration time.

To disable the additional dependency:

COMPILER_ENABLE_GTEST=OFF

## Running tests

Configure and build the project in Visual Studio.

Run from Developer PowerShell:

powershell -ExecutionPolicy Bypass -File run-tests.ps1

A release must not be tagged until all required
tests have passed and manual GUI testing is complete.