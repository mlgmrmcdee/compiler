#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace mc {

inline constexpr std::array<std::string_view, 12> TW = {
    "#", "@", "&", "if", "then", "else",
    "for", "to", "do", "while", "read", "write"
};

inline constexpr std::array<std::string_view, 22> TL = {
    "NE", "EQ", "LT", "LE", "GT", "GE",
    "plus", "min", "or", "mult", "div", "and",
    "as", "~", "{", ";", "}", ":", "(", ",", ")", "!"
};

enum class TableKind {
    Keyword = 1,
    Separator = 2,
    Number = 3,
    Identifier = 4,
    Boolean = 6,
    Newline = 7
};

struct Token {
    TableKind table;
    std::size_t index;
    std::size_t line;
    std::size_t column;
    std::string text;
};

struct Diagnostic {
    std::size_t line;
    std::size_t column;
    std::string message;
};

struct Number {
    std::string text;
    std::variant<std::int64_t, double> value;
};

struct LexerResult {
    std::vector<Token> tokens;
    std::vector<std::string> identifiers;
    std::vector<Number> numbers;
    std::vector<Diagnostic> errors;

    bool ok() const { return errors.empty(); }
};

class Lexer {
public:
    LexerResult scan(std::string_view source) const;
};

}