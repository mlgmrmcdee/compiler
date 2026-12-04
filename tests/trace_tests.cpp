#include "lexer.hpp"
#include "semantic.hpp"
#include "interpreter.hpp"

#include <iostream>
#include <sstream>
#include <vector>

int main() {
    const auto lexical = mc::Lexer{}.scan(
        "{ x : #; x as 2 plus 3; write(x); }"
    );

    if (!lexical.ok())
        return 1;

    const auto semantic =
        mc::SemanticAnalyzer{}.analyze(lexical.tokens);

    if (!semantic.ok())
        return 2;

    std::istringstream input;
    std::ostringstream output;

    std::vector<mc::TraceStep> trace;

    const auto runtime = mc::Interpreter{}.execute(
        semantic,
        input,
        output,
        1000,
        [&](const mc::TraceStep& step) {
            trace.push_back(step);
        }
    );

    int failures = 0;

    auto check = [&](bool condition, const char* name) {
        std::cout
            << (condition ? "PASS: " : "FAIL: ")
            << name << '\n';

        if (!condition)
            ++failures;
    };

    check(runtime.ok(), "Execution succeeds");

    check(output.str() == "5\n", "Correct output");

    check(
        trace.size() == runtime.steps,
        "One trace per executed instruction"
    );

    check(
        !trace.empty() && trace.front().step == 1,
        "Trace starts at step one"
    );

    check(
        !trace.empty() &&
        trace.front().instruction == 0,
        "Trace starts at address zero"
    );

    check(
        !trace.empty() &&
        trace.back().operation == "HALT",
        "Trace ends at HALT"
    );

    check(
        !trace.empty() &&
        trace.back().stack == "[]",
        "Final stack is empty"
    );

    check(
        !trace.empty() &&
        trace.back().memory.find("x=5") !=
            std::string::npos,
        "Final variable memory is correct"
    );

    bool foundAddition = false;

    for (const auto& step : trace) {
        if (step.operation == "plus" &&
            step.stack.find("5") != std::string::npos) {
            foundAddition = true;
        }
    }

    check(foundAddition, "Addition appears in trace");

    std::cout << "Failures: " << failures << '\n';

    return failures ? 1 : 0;
}