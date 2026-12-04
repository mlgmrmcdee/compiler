#include "lexer.hpp"
#include "semantic.hpp"
#include "poliz.hpp"

#include <algorithm>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

using mc::OpCode;

mc::SemanticResult compile(std::string_view source) {
    auto lex = mc::Lexer{}.scan(source);

    if (!lex.ok()) {
        mc::SemanticResult result;
        result.errors = lex.errors;
        return result;
    }

    return mc::SemanticAnalyzer{}.analyze(lex.tokens);
}

std::string flat(const mc::PolizProgram& program) {
    std::string result;

    for (const auto& instruction : program.code) {
        if (!result.empty())
            result += ' ';

        result += mc::formatInstruction(program, instruction);
    }

    return result;
}

bool validLabels(const mc::PolizProgram& program) {
    for (std::size_t i = 0; i < program.code.size(); ++i) {
        const auto& instruction = program.code[i];

        if (instruction.op == OpCode::PushLabel) {
            if (instruction.operand >= program.code.size())
                return false;

            if (i + 1 >= program.code.size())
                return false;

            auto next = program.code[i + 1].op;

            if (next != OpCode::Jump &&
                next != OpCode::JumpFalse)
                return false;
        }

        if (instruction.op == OpCode::Jump ||
            instruction.op == OpCode::JumpFalse) {
            if (i == 0 ||
                program.code[i - 1].op != OpCode::PushLabel)
                return false;
        }
    }

    return true;
}

std::size_t count(
    const mc::PolizProgram& program, OpCode op
) {
    return static_cast<std::size_t>(std::count_if(
        program.code.begin(), program.code.end(),
        [op](const auto& instruction) {
            return instruction.op == op;
        }
    ));
}

int main() {
    int passed = 0;
    int failed = 0;

    auto check = [&](bool ok, const char* name) {
        std::cout << (ok ? "[PASS] " : "[FAIL] ")
                  << name << '\n';

        if (ok) ++passed;
        else ++failed;
    };

    auto exact = [&](std::string_view source,
                     std::string_view expected,
                     const char* name) {
        auto result = compile(source);
        auto actual = flat(result.poliz);

        bool ok = result.ok() && actual == expected;

        check(ok, name);

        if (!ok) {
            std::cout << "Expected: " << expected
                      << "\nActual:   " << actual << '\n';

            for (const auto& error : result.errors)
                std::cout << error.message << '\n';
        }
    };

    exact("{}", "HALT", "Empty program");

    exact("{x:#;}", "HALT", "Declaration generates no code");

    exact("{x:#;x as 5;}",
          "&x 5 as HALT", "Assignment");

    exact("{x:#;x as 2 plus 3 mult 4;}",
          "&x 2 3 4 mult plus as HALT",
          "Arithmetic precedence");

    exact("{x:#;x as (2 plus 3) mult 4;}",
          "&x 2 3 plus 4 mult as HALT",
          "Parenthesized precedence");

    exact("{write(10 min 3 min 2);}",
          "10 3 min 2 min WRITE HALT",
          "Left associativity");

    exact("{write(101B,17O,0FFH);}",
          "5 WRITE 15 WRITE 255 WRITE HALT",
          "Numeric base conversion");

    exact("{write(1.25E+2);}",
          "125 WRITE HALT", "Real constant");

    exact("{write(~false);}",
          "false ~ WRITE HALT", "Negation");

    exact("{write(true and false or true);}",
          "true false and true or WRITE HALT",
          "Logical precedence");

    exact("{write(2 LT 3);}",
          "2 3 LT WRITE HALT", "Comparison");

    exact("{x:#;read(x);write(x);}",
          "&x READ x WRITE HALT", "Read and write");

    exact("{x,y:#;read(x,y);}",
          "&x READ &y READ HALT", "Multiple input");

    exact("{write(1,2,3);}",
          "1 WRITE 2 WRITE 3 WRITE HALT",
          "Multiple output");

    exact("{if true then write(1);}",
          "true L5 UPL 1 WRITE HALT",
          "If without else");

    exact("{if true then write(1) else write(2);}",
          "true L7 UPL 1 WRITE L9 BP 2 WRITE HALT",
          "If with else");

    exact("{while false do write(1);}",
          "false L7 UPL 1 WRITE L0 BP HALT",
          "While loop");

    exact("{x:#;x as 1:write(x);}",
          "&x 1 as x WRITE HALT",
          "Compound operator");

    auto fixed = compile(
        "{i:#;for i as 1 to 3 do write(i);}"
    );

    check(fixed.ok(), "For compilation");
    check(validLabels(fixed.poliz), "For labels");

    check(
        flat(fixed.poliz) ==
        "&i 1 as &$limit1 3 as i $limit1 LE L20 UPL "
        "i WRITE &i i 1 plus as L6 BP HALT",
        "For instruction sequence"
    );

    check(fixed.poliz.variables.size() == 2,
          "Hidden upper bound variable");

    auto nested = compile(
        "{i,j:#;"
        "for i as 1 to 3 do "
        "for j as 1 to 2 do write(i,j);}"
    );

    check(nested.ok(), "Nested loops");
    check(validLabels(nested.poliz), "Nested loop labels");

    check(nested.poliz.variables.size() == 4,
          "Independent loop temporaries");

    auto branch = compile(
        "{if true then if false then write(1) "
        "else write(2) else write(3);}"
    );

    check(branch.ok(), "Nested if");
    check(validLabels(branch.poliz), "Nested if labels");

    check(count(branch.poliz, OpCode::JumpFalse) == 2,
          "Nested if conditional jumps");

    check(count(branch.poliz, OpCode::Jump) == 2,
          "Nested if unconditional jumps");

    auto mixed = compile(
        "{i,x:#;x as 0;"
        "for i as 1 to 3 do "
        "if i GT 1 then x as x plus i "
        "else x as x plus 1;"
        "write(x);}"
    );

    check(mixed.ok(), "Mixed control flow");
    check(validLabels(mixed.poliz), "Mixed flow labels");

    auto bound = compile(
        "{i,n:#;n as 3;"
        "for i as 1 to n plus 1 do write(i);}"
    );

    check(bound.ok(), "Computed loop bound");

    check(
        flat(bound.poliz).find(
            "&$limit1 n 1 plus as"
        ) != std::string::npos,
        "Loop bound evaluated before loop"
    );

    auto invalid = compile("{x:#;x as true;}");

    check(!invalid.ok(), "Semantic error blocks generation");
    check(invalid.poliz.code.empty(), "No invalid POLIZ");

    auto badSyntax = compile("{write(1)}");

    check(!badSyntax.ok(), "Syntax error blocks generation");
    check(badSyntax.poliz.code.empty(), "No malformed POLIZ");

    auto badLex = compile("{write(102B);}");

    check(!badLex.ok(), "Lexical error blocks generation");

    auto real = compile("{write(125.0);}");

    check(real.ok() &&
          !real.poliz.code.empty() &&
          std::holds_alternative<double>(
              real.poliz.code.front().value
          ),
          "Real type preserved in POLIZ");

    auto interleaved = compile(
        "{i:#;for i as 1 to 2 do write(i);"
        "x:#;x as 5;write(x);}"
    );

    check(interleaved.ok(), "Declaration after loop");

    check(
        flat(interleaved.poliz).find("&x 5 as x WRITE")
            != std::string::npos,
        "Variable addresses after temporary"
    );

    std::cout << "\nPassed: " << passed
              << "\nFailed: " << failed << '\n';

    return failed == 0 ? 0 : 1;
}