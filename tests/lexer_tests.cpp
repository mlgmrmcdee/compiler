#include "lexer.hpp"
#include <iostream>

int main() {
    mc::Lexer lexer;
    int passed = 0, failed = 0;

    auto check = [&](bool ok, const char* name) {
        std::cout << (ok ? "[PASS] " : "[FAIL] ") << name << '\n';
        if (ok) ++passed;
        else ++failed;
    };

    check(mc::TW.size() == 12, "Keyword table size");
    check(mc::TL.size() == 22, "Separator table size");
    check(mc::TW[0] == "#", "Keyword numbering");
    check(mc::TL[12] == "as", "Separator numbering");
    check(mc::TL[21] == "!", "Comment delimiter numbering");

    check(lexer.scan("101B").ok(), "Binary");
    check(lexer.scan("17O").ok(), "Octal");
    check(lexer.scan("123D").ok(), "Decimal");
    check(lexer.scan("0FFH").ok(), "Hexadecimal");
    check(lexer.scan("123").ok(), "Decimal without suffix");
    check(lexer.scan(".5").ok(), "Fraction");
    check(lexer.scan("1.25").ok(), "Real");
    check(lexer.scan("2E-3").ok(), "Exponent");
    check(lexer.scan("1.25E+2").ok(), "Real with exponent");

    check(!lexer.scan("102B").ok(), "Invalid binary");
    check(!lexer.scan("89O").ok(), "Invalid octal");
    check(!lexer.scan("0GH").ok(), "Invalid hexadecimal");
    check(!lexer.scan("1E+").ok(), "Invalid exponent");
    check(!lexer.scan("5.").ok(), "Missing fraction");
    check(!lexer.scan("1.2.3").ok(), "Repeated decimal point");

    check(!lexer.scan("! open").ok(), "Unclosed comment");
    check(!lexer.scan("$").ok(), "Unknown character");

    auto comment = lexer.scan("! comment\ntext ! x");
    check(comment.ok() && comment.tokens.size() == 1 &&
          comment.tokens[0].line == 2, "Multiline comment");

    auto ids = lexer.scan("x x X");
    check(ids.identifiers.size() == 2 &&
          ids.tokens[0].index == ids.tokens[1].index,
          "Identifier deduplication and case sensitivity");

    auto nl = lexer.scan("x\r\ny");
    check(nl.tokens.size() == 3 &&
          nl.tokens[1].table == mc::TableKind::Newline &&
          nl.tokens[2].line == 2, "Windows newline");

    auto logic = lexer.scan("true false");
    check(logic.tokens.size() == 2 &&
          logic.tokens[0].table == mc::TableKind::Boolean,
          "Boolean constants");

    auto num = lexer.scan("101B 17O 0FFH");
    check(num.ok() && num.numbers.size() == 3 &&
          std::get<std::int64_t>(num.numbers[0].value) == 5 &&
          std::get<std::int64_t>(num.numbers[1].value) == 15 &&
          std::get<std::int64_t>(num.numbers[2].value) == 255,
          "Numeric conversion");

    auto program = lexer.scan("{x:#; x as 5; write(x);}");
    check(program.ok(), "Complete program");

    std::cout << "\nPassed: " << passed
              << "\nFailed: " << failed << '\n';
    return failed == 0 ? 0 : 1;
}