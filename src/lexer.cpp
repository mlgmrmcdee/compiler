#include "lexer.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <optional>

namespace mc {
namespace {

bool digit(char c) {
    return c >= '0' && c <= '9';
}

bool letter(char c) {
    return (c >= 'a' && c <= 'z') ||
           (c >= 'A' && c <= 'Z');
}

bool alnum(char c) {
    return letter(c) || digit(c);
}

char upper(char c) {
    return c >= 'a' && c <= 'z'
        ? static_cast<char>(c - 'a' + 'A') : c;
}

template<class T>
std::size_t look(const T& table, std::string_view text) {
    for (std::size_t i = 0; i < table.size(); ++i)
        if (table[i] == text) return i + 1;
    return 0;
}

bool validDigits(std::string_view s, int base) {
    if (s.empty()) return false;
    for (char c : s) {
        c = upper(c);
        int n = digit(c) ? c - '0' :
            (c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1);
        if (n < 0 || n >= base) return false;
    }
    return true;
}

bool realShape(std::string_view s) {
    std::size_t p = 0;
    while (p < s.size() && digit(s[p])) ++p;
    const bool whole = p != 0;
    bool dot = false;
    bool exp = false;

    if (p < s.size() && s[p] == '.') {
        dot = true;
        ++p;
        const auto start = p;
        while (p < s.size() && digit(s[p])) ++p;
        if (p == start) return false;
    }

    if (!whole && !dot) return false;

    if (p < s.size() && upper(s[p]) == 'E') {
        exp = true;
        ++p;
        if (p < s.size() && (s[p] == '+' || s[p] == '-'))
            ++p;
        const auto start = p;
        while (p < s.size() && digit(s[p])) ++p;
        if (p == start) return false;
    }

    return p == s.size() && (dot || exp);
}

using NumericValue = std::variant<std::int64_t, double>;

std::optional<NumericValue> parseNumber(std::string_view s) {
    if (s.empty()) return std::nullopt;

    int base = 10;
    auto body = s;

    switch (upper(s.back())) {
    case 'B': base = 2;  body.remove_suffix(1); break;
    case 'O': base = 8;  body.remove_suffix(1); break;
    case 'D': base = 10; body.remove_suffix(1); break;
    case 'H': base = 16; body.remove_suffix(1); break;
    default: break;
    }

    if (!body.empty() && digit(body.front()) &&
        validDigits(body, base)) {
        std::int64_t value = 0;
        auto r = std::from_chars(
            body.data(), body.data() + body.size(), value, base
        );
        if (r.ec == std::errc{} &&
            r.ptr == body.data() + body.size())
            return NumericValue{value};

        return std::nullopt;
    }

    if (realShape(s)) {
        double value = 0;
        auto r = std::from_chars(
            s.data(), s.data() + s.size(), value,
            std::chars_format::general
        );
        if (r.ec == std::errc{} &&
            r.ptr == s.data() + s.size() && std::isfinite(value))
            return NumericValue{value};
    }

    return std::nullopt;
}

}

LexerResult Lexer::scan(std::string_view source) const {
    LexerResult result;
    std::size_t p = 0, line = 1, col = 1;

    if (source.starts_with("\xEF\xBB\xBF")) p = 3;

    auto advance = [&]() {
        if (source[p] == '\r' || source[p] == '\n') {
            if (source[p] == '\r' &&
                p + 1 < source.size() && source[p + 1] == '\n')
                ++p;
            ++p;
            ++line;
            col = 1;
        } else {
            ++p;
            ++col;
        }
    };

    auto emit = [&](TableKind kind, std::size_t index,
                    std::size_t ln, std::size_t cl,
                    std::string_view text) {
        result.tokens.push_back(
            {kind, index, ln, cl, std::string(text)}
        );
    };

    auto error = [&](std::size_t ln, std::size_t cl,
                     std::string message) {
        result.errors.push_back({ln, cl, std::move(message)});
    };

    while (p < source.size()) {
        char c = source[p];
        const auto ln = line, cl = col;
        const auto start = p;

        if (c == ' ' || c == '\t') {
            advance();
            continue;
        }

        if (c == '\r' || c == '\n') {
            advance();
            emit(TableKind::Newline, 1, ln, cl, "\\n");
            continue;
        }

        if (c == '!') {
            advance();
            while (p < source.size() && source[p] != '!')
                advance();

            if (p == source.size()) {
                error(ln, cl, "Unclosed comment");
                break;
            }

            advance();
            continue;
        }

        if (letter(c)) {
            while (p < source.size() && alnum(source[p]))
                advance();

            auto word = source.substr(start, p - start);

            if (auto k = look(TW, word))
                emit(TableKind::Keyword, k, ln, cl, word);
            else if (auto k = look(TL, word))
                emit(TableKind::Separator, k, ln, cl, word);
            else if (word == "true" || word == "false")
                emit(TableKind::Boolean,
                     word == "true" ? 1 : 2, ln, cl, word);
            else {
                auto k = look(result.identifiers, word);
                if (!k) {
                    result.identifiers.emplace_back(word);
                    k = result.identifiers.size();
                }
                emit(TableKind::Identifier, k, ln, cl, word);
            }
            continue;
        }

        if (digit(c) || c == '.') {
            advance();

            while (p < source.size()) {
                char next = source[p];
                if (alnum(next) || next == '.') {
                    advance();
                } else if ((next == '+' || next == '-') &&
                           upper(source[p - 1]) == 'E') {
                    advance();
                } else {
                    break;
                }
            }

            auto text = source.substr(start, p - start);
            auto value = parseNumber(text);

            if (!value) {
                error(ln, cl, "Invalid number: " + std::string(text));
                continue;
            }

            std::size_t k = 0;
            for (std::size_t i = 0; i < result.numbers.size(); ++i)
                if (result.numbers[i].text == text) {
                    k = i + 1;
                    break;
                }

            if (!k) {
                result.numbers.push_back({std::string(text), *value});
                k = result.numbers.size();
            }

            emit(TableKind::Number, k, ln, cl, text);
            continue;
        }

        auto text = source.substr(p, 1);
        if (auto k = look(TW, text))
            emit(TableKind::Keyword, k, ln, cl, text);
        else if (auto k = look(TL, text))
            emit(TableKind::Separator, k, ln, cl, text);
        else
            error(ln, cl, "Unknown character: " + std::string(text));

        advance();
    }

    return result;
}

}