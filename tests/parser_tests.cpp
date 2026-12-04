#include "lexer.hpp"
#include "parser.hpp"

#include <iostream>
#include <string_view>

int main() {
    const mc::Lexer lexer;
    const mc::Parser parser;

    int passed = 0;
    int failed = 0;

    auto check = [&](std::string_view source,
                     bool expected,
                     const char* name) {
        const auto lex = lexer.scan(source);

        if (!lex.ok()) {
            std::cout << "[FAIL] " << name
                      << " (unexpected lexical error)\n";
            ++failed;
            return;
        }

        const auto result = parser.parse(lex.tokens);
        const bool ok = result.ok() == expected;

        std::cout << (ok ? "[PASS] " : "[FAIL] ")
                  << name << '\n';

        if (ok) {
            ++passed;
        } else {
            ++failed;

            for (const auto& e : result.errors) {
                std::cout << "  " << e.line << ':'
                          << e.column << ' '
                          << e.message << '\n';
            }
        }
    };

    // Valid syntax.

    check("{}", true, "Empty program");

    check("{x:#;}", true, "Integer declaration");
    check("{x:@;}", true, "Real declaration");
    check("{x:&;}", true, "Boolean declaration");
    check("{x,y,z:#;}", true, "Multiple identifiers");

    check("{x as 10;}", true, "Assignment");

    check("{x as 2 plus 3 mult 4;}",
          true, "Arithmetic expression");

    check("{x as (2 plus 3) mult 4;}",
          true, "Parenthesized expression");

    check("{x as ~false;}",
          true, "Unary operation");

    check("{x as true and false or true;}",
          true, "Logical expression");

    check("{x as a LT b;}",
          true, "Relation");

    check("{x as a NE b EQ c LE d GT e GE f;}",
          true, "Relation sequence");

    check("{read(x,y);}",
          true, "Input");

    check("{write(x,2 plus 3,true);}",
          true, "Output expressions");

    check("{if x LT y then write(x);}",
          true, "If without else");

    check("{if x LT y then write(x) else write(y);}",
          true, "If with else");

    check("{for i as 1 to 10 do write(i);}",
          true, "For loop");

    check("{while x LT 10 do x as x plus 1;}",
          true, "While loop");

    check("{x as 1:y as 2:write(x,y);}",
          true, "Colon compound operator");

    check("{x as 1\ny as 2\nwrite(x,y);}",
          true, "Newline compound operator");

    check("{if true then\nwrite(1)\nelse\nwrite(2);}",
          true, "Multiline conditional");

    check("{if true then if false then write(1)"
          " else write(2) else write(3);}",
          true, "Nested conditionals");

    check("{while x LT 10 do\nx as x plus 1"
          "\nwrite(x);}",
          true, "Compound loop body");

    check("{x:#;\r\nx as 1;\r\nwrite(x);\r\n}",
          true, "Windows line endings");

    check("{x:#;\n! comment !\nx as 1;}",
          true, "Comment between statements");

    check("{x as 1:\nwrite(x);}",
          true, "Newline after colon");

    check("{x as 1\n\nwrite(x)\n;\n}",
          true, "Formatting newlines");

    // Invalid syntax.

    check("x:#;}", false, "Missing opening brace");
    check("{x:#;", false, "Missing closing brace");
    check("{} {}", false, "Extra program");
    check("{x:#}", false, "Missing semicolon");
    check("{;}", false, "Empty operator");
    check("{x,:#;}", false, "Missing identifier");
    check("{x:;}", false, "Missing type");
    check("{x:10;}", false, "Invalid type");
    check("{x 10;}", false, "Missing assignment keyword");
    check("{x as ;}", false, "Missing expression");

    check("{x as 1 plus;}",
          false, "Missing right operand");

    check("{x as (1 plus 2;}",
          false, "Missing closing parenthesis");

    check("{x as 1 2;}",
          false, "Adjacent operands");

    check("{if true write(1);}",
          false, "Missing then");

    check("{if true then;}",
          false, "Missing conditional body");

    check("{if true then write(1) else;}",
          false, "Missing else body");

    check("{else write(1);}",
          false, "Unexpected else");

    check("{for i as 1 10 do write(i);}",
          false, "Missing to");

    check("{for i as 1 to 10 write(i);}",
          false, "Missing do in for");

    check("{while true write(1);}",
          false, "Missing do in while");

    check("{while true do;}",
          false, "Missing while body");

    check("{read();}", false, "Empty read");
    check("{read(1);}", false, "Read numeric literal");
    check("{read(x,);}", false, "Read trailing comma");
    check("{write();}", false, "Empty write");
    check("{write(1,);}", false, "Write trailing comma");
    check("{write(1;}", false, "Missing write parenthesis");
    check("{x as 1:;}", false, "Missing compound operator");

    check("{x as 1 y as 2;}",
          false, "Missing operator separator");

    check("{x as 1 plus\n2;}",
          false, "Newline inside expression");

    check("{x as 1; write(1) else write(2);}",
          false, "Else without if");

    // Syntax must not perform semantic checks.

    check("{undeclared as 1;}",
          true, "Undeclared identifier is semantic");

    check("{x:#;x:@;}",
          true, "Duplicate declaration is semantic");

    check("{if 123 then write(1);}",
          true, "Condition type is semantic");

    check("{x:#;x as true;}",
          true, "Assignment type is semantic");

    std::cout << "\nPassed: " << passed
              << "\nFailed: " << failed << '\n';

    return failed == 0 ? 0 : 1;
}