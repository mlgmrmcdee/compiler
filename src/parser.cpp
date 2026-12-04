#include "parser.hpp"

#include <initializer_list>
#include <stdexcept>
#include <utility>

namespace mc {
namespace {

struct ParseError {
    Diagnostic diagnostic;
};

class RecursiveDescent {
public:
    explicit RecursiveDescent(const std::vector<Token>& tokens)
        : tokens_(tokens) {}

    ParserResult run() {
        ParserResult result;

        try {
            program();
        } catch (const ParseError& e) {
            result.errors.push_back(e.diagnostic);
        }

        return result;
    }

private:
    const std::vector<Token>& tokens_;
    std::size_t pos_ = 0;

    bool end() const {
        return pos_ >= tokens_.size();
    }

    bool at(std::string_view text) const {
        return !end() && tokens_[pos_].text == text;
    }

    bool kind(TableKind table) const {
        return !end() && tokens_[pos_].table == table;
    }

    bool newline() const {
        return kind(TableKind::Newline);
    }

    bool oneOf(
        std::initializer_list<std::string_view> values
    ) const {
        for (auto value : values) {
            if (at(value)) return true;
        }

        return false;
    }

    bool accept(std::string_view text) {
        if (!at(text)) return false;
        ++pos_;
        return true;
    }

    void skipNewlines() {
        while (newline()) ++pos_;
    }

    [[noreturn]] void fail(std::string message) const {
        if (!end()) {
            const auto& token = tokens_[pos_];

            throw ParseError{{
                token.line,
                token.column,
                std::move(message) +
                    "; found '" + token.text + "'"
            }};
        }

        std::size_t line = 1;
        std::size_t column = 1;

        if (!tokens_.empty()) {
            const auto& last = tokens_.back();

            line = last.line;
            column = last.column + last.text.size();

            if (last.table == TableKind::Newline) {
                ++line;
                column = 1;
            }
        }

        throw ParseError{{
            line,
            column,
            std::move(message) + "; found end of input"
        }};
    }

    void expect(std::string_view text) {
        if (!accept(text)) {
            fail("Expected '" + std::string(text) + "'");
        }
    }

    void identifier() {
        if (!kind(TableKind::Identifier)) {
            fail("Expected identifier");
        }

        ++pos_;
    }

    bool startsDeclaration() const {
        if (!kind(TableKind::Identifier)) return false;
        if (pos_ + 1 >= tokens_.size()) return false;

        const auto& next = tokens_[pos_ + 1];

        return next.text == "," || next.text == ":";
    }

    bool startsSimple() const {
        return kind(TableKind::Identifier) ||
               oneOf({"if", "for", "while", "read", "write"});
    }

    // program ::= "{" {(declaration | operator) ";"} "}"
    void program() {
        skipNewlines();
        expect("{");
        skipNewlines();

        while (!at("}")) {
            if (end()) fail("Expected '}'");

            if (startsDeclaration()) {
                declaration();
            } else {
                statement();
            }

            skipNewlines();
            expect(";");
            skipNewlines();
        }

        expect("}");
        skipNewlines();

        if (!end()) {
            fail("Unexpected tokens after program");
        }
    }

    // declaration ::= ID {"," ID} ":" type
    void declaration() {
        identifier();

        while (accept(",")) {
            identifier();
        }

        expect(":");
        type();
    }

    // type ::= "#" | "@" | "&"
    void type() {
        if (!oneOf({"#", "@", "&"})) {
            fail("Expected type '#', '@' or '&'");
        }

        ++pos_;
    }

    // operator ::= simple {separator simple}
    // separator ::= ":" | NL
    void statement() {
        simple();

        while (true) {
            if (accept(":")) {
                skipNewlines();

                if (!startsSimple()) {
                    fail("Expected operator after ':'");
                }

                simple();
                continue;
            }

            if (newline()) {
                skipNewlines();

                // Formatting newlines before boundaries.
                if (end() || oneOf({";", "}", "else"})) {
                    return;
                }

                if (!startsSimple()) {
                    fail("Expected operator after newline");
                }

                simple();
                continue;
            }

            return;
        }
    }

    // simple ::= assignment | if | for | while | read | write
    void simple() {
        if (kind(TableKind::Identifier)) {
            assignment();
        } else if (at("if")) {
            conditional();
        } else if (at("for")) {
            fixedLoop();
        } else if (at("while")) {
            conditionalLoop();
        } else if (at("read")) {
            input();
        } else if (at("write")) {
            output();
        } else {
            fail("Expected operator");
        }
    }

    // assignment ::= ID "as" expression
    void assignment() {
        identifier();
        expect("as");
        expression();
    }

    // if ::= "if" expression "then" operator ["else" operator]
    void conditional() {
        expect("if");
        expression();
        expect("then");
        skipNewlines();
        statement();

        // Else belongs to the nearest unfinished if.
        if (accept("else")) {
            skipNewlines();
            statement();
        }
    }

    // for ::= "for" assignment "to" expression "do" operator
    void fixedLoop() {
        expect("for");
        assignment();
        expect("to");
        expression();
        expect("do");
        skipNewlines();
        statement();
    }

    // while ::= "while" expression "do" operator
    void conditionalLoop() {
        expect("while");
        expression();
        expect("do");
        skipNewlines();
        statement();
    }

    // read ::= "read" "(" ID {"," ID} ")"
    void input() {
        expect("read");
        expect("(");
        identifier();

        while (accept(",")) {
            identifier();
        }

        expect(")");
    }

    // write ::= "write" "(" expression {"," expression} ")"
    void output() {
        expect("write");
        expect("(");
        expression();

        while (accept(",")) {
            expression();
        }

        expect(")");
    }

    // expression ::= operand {relation operand}
    void expression() {
        operand();

        while (oneOf({"NE", "EQ", "LT", "LE", "GT", "GE"})) {
            ++pos_;
            operand();
        }
    }

    // operand ::= term {addop term}
    void operand() {
        term();

        while (oneOf({"plus", "min", "or"})) {
            ++pos_;
            term();
        }
    }

    // term ::= factor {mulop factor}
    void term() {
        factor();

        while (oneOf({"mult", "div", "and"})) {
            ++pos_;
            factor();
        }
    }

    // factor ::= ID | number | boolean | "~" factor
    //          | "(" expression ")"
    void factor() {
        if (kind(TableKind::Identifier) ||
            kind(TableKind::Number) ||
            kind(TableKind::Boolean)) {
            ++pos_;
            return;
        }

        if (accept("~")) {
            factor();
            return;
        }

        if (accept("(")) {
            expression();
            expect(")");
            return;
        }

        fail("Expected expression operand");
    }
};

}

ParserResult Parser::parse(
    const std::vector<Token>& tokens
) const {
    return RecursiveDescent(tokens).run();
}

}