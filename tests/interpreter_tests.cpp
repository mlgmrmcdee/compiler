#include "lexer.hpp"
#include "semantic.hpp"
#include "interpreter.hpp"

#include <cmath>
#include <iostream>
#include <limits>
#include <sstream>
#include <string_view>

using mc::Value;
using Int = std::int64_t;

mc::SemanticResult compile(std::string_view source) {
    auto lex = mc::Lexer{}.scan(source);

    if (!lex.ok()) {
        mc::SemanticResult result;
        result.errors = lex.errors;
        return result;
    }

    return mc::SemanticAnalyzer{}.analyze(lex.tokens);
}

mc::RuntimeResult run(
    std::string_view source,
    std::string_view input = "",
    std::size_t maxSteps = 1000000
) {
    auto compiled = compile(source);

    std::istringstream in{std::string(input)};
    std::ostringstream out;

    return mc::Interpreter{}.execute(
        compiled, in, out, maxSteps
    );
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
                     std::vector<Value> expected,
                     const char* name,
                     std::string_view input = "") {
        auto result = run(source, input);

        bool ok = result.ok() &&
                  result.output == expected;

        check(ok, name);

        if (!ok) {
            if (result.error)
                std::cout << result.error->message << '\n';

            std::cout << "Expected: ";

            for (const auto& v : expected)
                std::cout << mc::formatValue(v) << ' ';

            std::cout << "\nActual: ";

            for (const auto& v : result.output)
                std::cout << mc::formatValue(v) << ' ';

            std::cout << '\n';
        }
    };

    auto error = [&](std::string_view source,
                     std::string_view expected,
                     const char* name,
                     std::string_view input = "") {
        auto result = run(source, input);

        check(
            !result.ok() &&
            result.error->message.find(expected)
                != std::string::npos,
            name
        );
    };

    exact("{}", {}, "Empty program");

    exact("{x:#;x as 5;write(x);}",
          {Int{5}}, "Integer assignment");

    exact("{x:@;x as 5;write(x);}",
          {5.0}, "Integer to real conversion");

    exact("{x:&;x as true;write(x);}",
          {true}, "Boolean assignment");

    exact("{write(2 plus 3 mult 4);}",
          {Int{14}}, "Arithmetic precedence");

    exact("{write((2 plus 3) mult 4);}",
          {Int{20}}, "Parentheses");

    exact("{write(10 min 3 min 2);}",
          {Int{5}}, "Left associativity");

    exact("{write(10 div 3);}",
          {Int{3}}, "Integer division");

    exact("{write((0 min 10) div 3);}",
          {Int{-3}}, "Negative integer division");

    exact("{write(10 div 4.0);}",
          {2.5}, "Real division");

    exact("{write(2 plus 1.5);}",
          {3.5}, "Mixed arithmetic");

    exact("{write(101B,17O,0FFH,123D);}",
          {Int{5},Int{15},Int{255},Int{123}},
          "Numeric bases");

    exact("{write(.5,1.25E+2);}",
          {0.5,125.0}, "Real literals");

    exact("{write(true and false);}",
          {false}, "Logical and");

    exact("{write(true or false);}",
          {true}, "Logical or");

    exact("{write(~false);}",
          {true}, "Logical negation");

    exact("{write(1 EQ 1,1 NE 2,1 LT 2,"
          "2 LE 2,3 GT 2,3 GE 3);}",
          {true,true,true,true,true,true},
          "All comparison operators");

    exact("{write(true EQ false,true NE false);}",
          {false,true}, "Boolean comparison");

    exact("{write(1 EQ 1.0,2 GT 1.5);}",
          {true,true}, "Mixed comparison");

    exact("{write(9007199254740993 GT 9007199254740992.0);}",
          {true}, "Large integer mixed comparison");

    exact("{if true then write(1) else write(2);}",
          {Int{1}}, "If true branch");

    exact("{if false then write(1) else write(2);}",
          {Int{2}}, "If false branch");

    exact("{if false then write(1);write(2);}",
          {Int{2}}, "If without else");

    exact("{if true then if false then write(1)"
          " else write(2) else write(3);}",
          {Int{2}}, "Nested if");

    exact("{i:#;i as 1;"
          "while i LE 3 do write(i):i as i plus 1;}",
          {Int{1},Int{2},Int{3}}, "While loop");

    exact("{while false do write(1);write(2);}",
          {Int{2}}, "While zero iterations");

    exact("{i:#;for i as 1 to 3 do write(i);}",
          {Int{1},Int{2},Int{3}}, "For inclusive bound");

    exact("{i:#;for i as 3 to 1 do write(i);write(i);}",
          {Int{3}}, "For zero iterations");

    exact("{i:#;for i as 1 to 3 do write(i);write(i);}",
          {Int{1},Int{2},Int{3},Int{4}},
          "For final counter");

    exact("{i,n:#;n as 3;"
          "for i as 1 to n do write(i):n as 1;}",
          {Int{1},Int{2},Int{3}},
          "For bound evaluated once");

    exact("{i,j:#;"
          "for i as 1 to 2 do "
          "for j as 1 to 2 do write(i mult 10 plus j);}",
          {Int{11},Int{12},Int{21},Int{22}},
          "Nested for loops");

    exact("{i,x:#;x as 0;"
          "for i as 1 to 3 do "
          "if i GT 1 then x as x plus i "
          "else x as x plus 1;write(x);}",
          {Int{6}}, "Mixed control flow");

    exact("{x:#;read(x);write(x);}",
          {Int{-42}}, "Signed integer input", "-42");

    exact("{x:@;read(x);write(x);}",
          {-1.25}, "Real input", "-1.25");

    exact("{x:&;read(x);write(x);}",
          {true}, "Boolean input", "true");

    exact("{x:&;read(x);write(x);}",
          {false}, "Numeric Boolean input", "0");

    exact("{a:#;b:@;c:&;read(a,b,c);write(a,b,c);}",
          {Int{7},2.5,true}, "Multiple input", "7 2.5 1");

    exact("{x:#;read(x);write(x);}",
          {Int{42}}, "Explicit positive input", "+42");

    exact("{n,i,f:#;read(n);f as 1;"
          "for i as 1 to n do f as f mult i;write(f);}",
          {Int{120}}, "Factorial", "5");

    exact("{a,b,steps:#;read(a,b);steps as 0;"
          "while a NE b do steps as steps plus 1:"
          "if a GT b then a as a min b "
          "else b as b min a;write(a,steps);}",
          {Int{6},Int{4}}, "GCD", "48 18");

    exact("{a,b:#;read(a,b);"
          "write(a mult b,2 mult (a plus b),"
          "a mult a plus b mult b,a mult 1.0 div b);}",
          {Int{24},Int{20},Int{52},1.5},
          "Rectangle", "6 4");

    exact("{year:#;read(year);"
          "write((year div 400 mult 400 EQ year) or "
          "((year div 4 mult 4 EQ year) and "
          "(year div 100 mult 100 NE year)));}",
          {true}, "Leap year 2000", "2000");

    exact("{year:#;read(year);"
          "write((year div 400 mult 400 EQ year) or "
          "((year div 4 mult 4 EQ year) and "
          "(year div 100 mult 100 NE year)));}",
          {false}, "Leap year 1900", "1900");

    exact("{low,high:#;scale,reading:@;valid:&;"
          "low as 101B plus 17O;high as 64H;"
          "scale as 1.25E-1;reading as 320D mult scale;"
          "valid as (reading GE low) and (reading LE high);"
          "write(reading,valid);}",
          {40.0,true}, "Sensor range");

    error("{write(1 div 0);}",
          "Division by zero", "Integer division by zero");

    error("{write(1.0 div 0.0);}",
          "Division by zero", "Real division by zero");

    error("{write(9223372036854775807 plus 1);}",
          "overflow", "Addition overflow");

    error("{write((0 min 9223372036854775807) min 2);}",
          "overflow", "Subtraction overflow");

    error("{write(9223372036854775807 mult 2);}",
          "overflow", "Multiplication overflow");

    error("{write(((0 min 9223372036854775807) min 1)"
          " div (0 min 1));}",
          "overflow", "Division overflow");

    error("{write(1E308 mult 10.0);}",
          "overflow", "Real overflow");

    error("{x:#;read(x);}",
          "Expected Integer", "Invalid integer input", "abc");

    error("{x:#;read(x);}",
          "Expected Integer", "Fractional integer input", "1.5");

    error("{x:@;read(x);}",
          "Expected finite Real", "Invalid real input", "nan");

    error("{x:&;read(x);}",
          "Expected Boolean", "Invalid Boolean input", "maybe");

    error("{x:#;read(x);}",
          "Input exhausted", "Missing input");

    error("{x:#;x as true;}",
          "invalid program", "Semantic error blocks execution");

    error("{write(1)}",
          "invalid program", "Syntax error blocks execution");

    error("{write(102B);}",
          "invalid program", "Lexical error blocks execution");

    auto infinite = run(
        "{while true do write(1);}", "", 100
    );

    check(
        !infinite.ok() &&
        infinite.error->message.find("step limit")
            != std::string::npos,
        "Infinite loop protection"
    );

    auto memory = run("{x,y:#;x as 7;}");

    check(
        memory.ok() &&
        memory.memory.size() == 2 &&
        memory.memory[0] == Value{Int{7}} &&
        !memory.memory[1].has_value(),
        "Final variable memory"
    );

    auto broken = compile("{}");

    broken.poliz.code.insert(
        broken.poliz.code.begin(),
        {mc::OpCode::Add}
    );

    std::istringstream in;
    std::ostringstream out;

    auto malformed = mc::Interpreter{}.execute(
        broken, in, out
    );

    check(
        !malformed.ok() &&
        malformed.error->message == "Stack underflow",
        "Malformed POLIZ stack protection"
    );

    auto jump = compile("{}");

    jump.poliz.code = {
        {mc::OpCode::PushLabel, 999},
        {mc::OpCode::Jump},
        {mc::OpCode::Halt}
    };

    auto invalidJump = mc::Interpreter{}.execute(
        jump, in, out
    );

    check(
        !invalidJump.ok() &&
        invalidJump.error->message == "Invalid jump target",
        "Malformed POLIZ jump protection"
    );

    std::cout << "\nPassed: " << passed
              << "\nFailed: " << failed << '\n';

    return failed == 0 ? 0 : 1;
}