#include "lexer.hpp"
#include "parser.hpp"
#include "semantic.hpp"

#include <iostream>
#include <string_view>

int main() {
    int passed = 0, failed = 0;

    auto check = [&](std::string_view source,
                     bool expected,
                     const char* name) {
        auto lex = mc::Lexer{}.scan(source);

        if (!lex.ok() ||
            !mc::Parser{}.parse(lex.tokens).ok()) {
            std::cout << "[FAIL] " << name
                      << " (invalid test syntax)\n";
            ++failed;
            return;
        }

        auto result = mc::SemanticAnalyzer{}.analyze(lex.tokens);
        bool ok = result.ok() == expected;

        std::cout << (ok ? "[PASS] " : "[FAIL] ")
                  << name << '\n';

        if (ok) {
            ++passed;
        } else {
            ++failed;

            for (const auto& e : result.errors)
                std::cout << "  " << e.message << '\n';
        }
    };

    // Valid programs.

    check("{}", true, "Empty program");
    check("{x:#;}", true, "Unused declaration");
    check("{x:#;x as 1;}", true, "Integer assignment");
    check("{x:@;x as 1.5;}", true, "Real assignment");
    check("{x:&;x as true;}", true, "Boolean assignment");
    check("{x:@;x as 1;}", true, "Integer to real");
    check("{x:#;x as 101B;}", true, "Binary literal type");
    check("{x:#;x as 17O;}", true, "Octal literal type");
    check("{x:#;x as 0FFH;}", true, "Hex literal type");
    check("{x:@;x as 1E2;}", true, "Exponent literal type");
    check("{x:#;x as 10 div 3;}", true, "Integer division");
    check("{x:@;x as 10 div 3.0;}", true, "Real division");
    check("{x:@;x as 1 plus 2.5;}", true, "Mixed arithmetic");
    check("{x:&;x as true and false;}", true, "Logical and");
    check("{x:&;x as true or false;}", true, "Logical or");
    check("{x:&;x as ~false;}", true, "Logical negation");
    check("{x:&;x as 1 LT 2.5;}", true, "Numeric relation");
    check("{x:&;x as true EQ false;}", true, "Boolean equality");
    check("{x:#;read(x);write(x);}", true, "Read initializes");
    check("{x:#;x as 1;x as x plus 1;}", true, "Self update");
    check("{x:#;X:@;}", true, "Case sensitive names");

    check("{x:#;if true then x as 1 else x as 2;write(x);}",
          true, "Both branches initialize");

    check("{x:#;x as 1;if true then x as 2;write(x);}",
          true, "Previously initialized variable");

    check("{i:#;for i as 1 to 5 do write(i);write(i);}",
          true, "For counter initialization");

    check("{x:#;x as 1;while x LT 10 do x as x plus 1;}",
          true, "While loop");

    check("{x:#;x as 1:write(x);}",
          true, "Compound operator");

    check("{x:#;write(1,true,2.5);}",
          true, "Output all types");

    // Invalid programs.

    check("{x:#;x:@;}", false, "Duplicate declaration");
    check("{x,x:#;}", false, "Duplicate in declaration");
    check("{x as 1;}", false, "Undeclared assignment");
    check("{write(x);}", false, "Undeclared output");
    check("{read(x);}", false, "Undeclared input");
    check("{x:#;write(x);}", false, "Uninitialized output");
    check("{x:#;x as x plus 1;}", false, "Uninitialized self update");
    check("{x:#;x as 1.5;}", false, "Real to integer");
    check("{x:#;x as true;}", false, "Boolean to integer");
    check("{x:@;x as false;}", false, "Boolean to real");
    check("{x:&;x as 1;}", false, "Integer to Boolean");
    check("{x:&;x as 1.5;}", false, "Real to Boolean");
    check("{write(true plus false);}", false, "Boolean arithmetic");
    check("{write(1 and 2);}", false, "Numeric and");
    check("{write(1 or true);}", false, "Mixed or");
    check("{write(~1);}", false, "Numeric negation");
    check("{write(true LT false);}", false, "Boolean ordering");
    check("{write(1 EQ true);}", false, "Mixed equality");
    check("{if 1 then write(1);}", false, "Numeric if condition");
    check("{while 1.5 do write(1);}", false, "Numeric while condition");

    check("{i:@;for i as 1 to 5 do write(i);}",
          false, "Real for counter");

    check("{i:#;for i as 1 to 5.5 do write(i);}",
          false, "Real for bound");

    check("{i:#;for i as 1 to true do write(i);}",
          false, "Boolean for bound");

    check("{x:#;if true then x as 1;write(x);}",
          false, "Only one branch initializes");

    check("{x:#;if true then x as 1 else write(x);}",
          false, "Branch state isolation");

    check("{x:#;while false do x as 1;write(x);}",
          false, "While may not initialize");

    check("{i,x:#;for i as 1 to 0 do x as 1;write(x);}",
          false, "For may not initialize");

    check("{x as 1;x:#;}", false, "Use before declaration");
    check("{write(1 LT 2 LT 3);}", false, "Invalid relation chain");

    std::cout << "\nPassed: " << passed
              << "\nFailed: " << failed << '\n';

    return failed == 0 ? 0 : 1;
}