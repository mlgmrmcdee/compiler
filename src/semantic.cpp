#include "semantic.hpp"
#include "parser.hpp"

#include <algorithm>
#include <initializer_list>
#include <utility>

namespace mc {

std::string_view typeName(ValueType type) {
    switch (type) {
    case ValueType::Integer: return "Integer (#)";
    case ValueType::Real: return "Real (@)";
    case ValueType::Boolean: return "Boolean (&)";
    }

    return "Unknown";
}

namespace {

using Type = ValueType;

struct SemanticError {
    Diagnostic diagnostic;
};

bool numeric(Type t) {
    return t == Type::Integer || t == Type::Real;
}

bool compatible(Type target, Type source) {
    return target == source ||
        (target == Type::Real && source == Type::Integer);
}

class SemanticPass {
public:
    explicit SemanticPass(const std::vector<Token>& tokens)
        : tokens_(tokens) {}

    SemanticResult run() {
        try {
            program();
            generator_.emit(OpCode::Halt);
            result_.poliz = generator_.finish();
        } catch (const SemanticError& e) {
            result_.errors.push_back(e.diagnostic);
        }

        return std::move(result_);
    }

private:
    const std::vector<Token>& tokens_;
    std::size_t pos_ = 0;
    SemanticResult result_;
    PolizGenerator generator_;

    bool end() const {
        return pos_ >= tokens_.size();
    }

    bool at(std::string_view text) const {
        return !end() && tokens_[pos_].text == text;
    }

    bool kind(TableKind table) const {
        return !end() && tokens_[pos_].table == table;
    }

    bool oneOf(
        std::initializer_list<std::string_view> values
    ) const {
        for (auto v : values)
            if (at(v)) return true;

        return false;
    }

    Token take() {
        return tokens_.at(pos_++);
    }

    bool accept(std::string_view text) {
        if (!at(text)) return false;
        ++pos_;
        return true;
    }

    void skipNewlines() {
        while (kind(TableKind::Newline)) ++pos_;
    }

    [[noreturn]] void fail(
        const Token& token, std::string message
    ) const {
        throw SemanticError{{
            token.line,
            token.column,
            std::move(message)
        }};
    }

    void expect(std::string_view text) {
        if (!accept(text)) {
            Token token = end()
                ? Token{TableKind::Separator, 0, 1, 1, ""}
                : tokens_[pos_];

            fail(token, "Expected " + std::string(text));
        }
    }

    std::size_t lookup(const Token& token) {
        for (std::size_t i = 0;
             i < result_.symbols.size(); ++i) {
            if (result_.symbols[i].name == token.text)
                return i;
        }

        fail(token, "Undeclared identifier: " + token.text);
    }

    void declare(const Token& token, Type type) {
        for (const auto& symbol : result_.symbols) {
            if (symbol.name == token.text)
                fail(token, "Duplicate declaration: " + token.text);
        }

        result_.symbols.push_back({
            token.text, type, false
        });

        generator_.variable(token.text);
    }

    // Definite initialization state.
    std::vector<bool> snapshot() const {
        std::vector<bool> state;

        for (const auto& symbol : result_.symbols)
            state.push_back(symbol.initialized);

        return state;
    }

    void restore(const std::vector<bool>& state) {
        for (std::size_t i = 0; i < state.size(); ++i)
            result_.symbols[i].initialized = state[i];
    }

    void merge(const std::vector<bool>& a,
               const std::vector<bool>& b) {
        for (std::size_t i = 0; i < a.size(); ++i)
            result_.symbols[i].initialized = a[i] && b[i];
    }

    bool startsDeclaration() const {
        return kind(TableKind::Identifier) &&
            pos_ + 1 < tokens_.size() &&
            (tokens_[pos_ + 1].text == "," ||
             tokens_[pos_ + 1].text == ":");
    }

    void program() {
        skipNewlines();
        expect("{");
        skipNewlines();

        while (!at("}")) {
            if (startsDeclaration())
                declaration();
            else
                statement();

            skipNewlines();
            expect(";");
            skipNewlines();
        }

        expect("}");
    }

    void declaration() {
        std::vector<Token> names;
        names.push_back(take());

        while (accept(","))
            names.push_back(take());

        expect(":");

        auto typeToken = take();

        Type type = Type::Integer;

        if (typeToken.text == "@")
            type = Type::Real;
        else if (typeToken.text == "&")
            type = Type::Boolean;

        for (const auto& name : names)
            declare(name, type);
    }

    void statement() {
        simple();

        while (true) {
            if (accept(":")) {
                skipNewlines();
                simple();
                continue;
            }

            if (kind(TableKind::Newline)) {
                skipNewlines();

                if (end() || oneOf({";", "}", "else"}))
                    return;

                simple();
                continue;
            }

            return;
        }
    }

    void simple() {
        if (kind(TableKind::Identifier))
            assignment();
        else if (at("if"))
            conditional();
        else if (at("for"))
            fixedLoop();
        else if (at("while"))
            conditionalLoop();
        else if (at("read"))
            input();
        else if (at("write"))
            output();
        else
            fail(tokens_.at(pos_), "Unexpected operator");
    }

    void assignment() {
        auto id = take();
        auto index = lookup(id);

        expect("as");

        generator_.emit(
            OpCode::PushAddress,
            generator_.variable(id.text)
        );

        auto source = expression();
        auto target = result_.symbols[index].type;

        if (!compatible(target, source)) {
            fail(id, "Incompatible assignment to " + id.text +
                ": " + std::string(typeName(source)) +
                " -> " + std::string(typeName(target)));
        }

        generator_.emit(OpCode::Store);
        result_.symbols[index].initialized = true;
    }

    void requireBoolean(Type type, const Token& token) {
        if (type != Type::Boolean)
            fail(token, "Condition must be Boolean");
    }

    void conditional() {
        auto keyword = take();

        requireBoolean(expression(), keyword);

        expect("then");
        skipNewlines();

        auto falseLabel = generator_.jump(OpCode::JumpFalse);

        auto before = snapshot();

        statement();

        auto afterThen = snapshot();

        if (accept("else")) {
            auto endLabel = generator_.jump(OpCode::Jump);

            generator_.patch(
                falseLabel, generator_.position()
            );

            restore(before);
            skipNewlines();
            statement();

            auto afterElse = snapshot();
            merge(afterThen, afterElse);

            generator_.patch(
                endLabel, generator_.position()
            );
        } else {
            merge(before, afterThen);

            generator_.patch(
                falseLabel, generator_.position()
            );
        }
    }

    void fixedLoop() {
        auto keyword = take();

        auto counter = tokens_.at(pos_);
        auto index = lookup(counter);

        if (result_.symbols[index].type != Type::Integer)
            fail(counter, "For counter must be Integer");

        auto counterAddress = generator_.variable(counter.text);

        assignment();

        expect("to");

        // Evaluate the upper bound exactly once.
        auto limit = generator_.temporary();

        generator_.emit(OpCode::PushAddress, limit);

        if (expression() != Type::Integer)
            fail(keyword, "For upper bound must be Integer");

        generator_.emit(OpCode::Store);

        expect("do");
        skipNewlines();

        auto loopStart = generator_.position();

        generator_.emit(OpCode::Load, counterAddress);
        generator_.emit(OpCode::Load, limit);
        generator_.emit(OpCode::LessEqual);

        auto exitLabel = generator_.jump(OpCode::JumpFalse);

        auto beforeBody = snapshot();

        statement();

        // counter := counter + 1
        generator_.emit(OpCode::PushAddress, counterAddress);
        generator_.emit(OpCode::Load, counterAddress);
        generator_.constant(std::int64_t{1});
        generator_.emit(OpCode::Add);
        generator_.emit(OpCode::Store);

        generator_.emit(OpCode::PushLabel, loopStart);
        generator_.emit(OpCode::Jump);

        generator_.patch(
            exitLabel, generator_.position()
        );

        restore(beforeBody);
    }

    void conditionalLoop() {
        auto keyword = take();

        auto loopStart = generator_.position();

        requireBoolean(expression(), keyword);

        expect("do");
        skipNewlines();

        auto exitLabel = generator_.jump(OpCode::JumpFalse);

        auto beforeBody = snapshot();

        statement();

        generator_.emit(OpCode::PushLabel, loopStart);
        generator_.emit(OpCode::Jump);

        generator_.patch(
            exitLabel, generator_.position()
        );

        restore(beforeBody);
    }

    void input() {
        expect("read");
        expect("(");

        do {
            auto id = take();
            auto index = lookup(id);

            generator_.emit(
                OpCode::PushAddress,
                generator_.variable(id.text)
            );

            generator_.emit(OpCode::Read);

            result_.symbols[index].initialized = true;
        } while (accept(","));

        expect(")");
    }

    void output() {
        expect("write");
        expect("(");

        do {
            expression();
            generator_.emit(OpCode::Write);
        } while (accept(","));

        expect(")");
    }

    void emitBinary(const Token& op) {
        const auto& text = op.text;

        if (text == "plus")
            generator_.emit(OpCode::Add);
        else if (text == "min")
            generator_.emit(OpCode::Subtract);
        else if (text == "mult")
            generator_.emit(OpCode::Multiply);
        else if (text == "div")
            generator_.emit(OpCode::Divide);
        else if (text == "and")
            generator_.emit(OpCode::And);
        else if (text == "or")
            generator_.emit(OpCode::Or);
        else if (text == "EQ")
            generator_.emit(OpCode::Equal);
        else if (text == "NE")
            generator_.emit(OpCode::NotEqual);
        else if (text == "LT")
            generator_.emit(OpCode::Less);
        else if (text == "LE")
            generator_.emit(OpCode::LessEqual);
        else if (text == "GT")
            generator_.emit(OpCode::Greater);
        else if (text == "GE")
            generator_.emit(OpCode::GreaterEqual);
        else
            fail(op, "Unknown POLIZ operation");
    }

    Type binary(const Token& op, Type left, Type right) {
        const auto& text = op.text;

        if (text == "and" || text == "or") {
            if (left != Type::Boolean ||
                right != Type::Boolean) {
                fail(op, "Logical operation requires Boolean operands");
            }

            return Type::Boolean;
        }

        if (text == "plus" || text == "min" ||
            text == "mult" || text == "div") {

            if (!numeric(left) || !numeric(right))
                fail(op, "Arithmetic operation requires numeric operands");

            return left == Type::Real || right == Type::Real
                ? Type::Real : Type::Integer;
        }

        if (text == "EQ" || text == "NE") {
            if ((numeric(left) && numeric(right)) ||
                (left == Type::Boolean &&
                 right == Type::Boolean)) {
                return Type::Boolean;
            }

            fail(op, "Incompatible equality operands");
        }

        if (text == "LT" || text == "LE" ||
            text == "GT" || text == "GE") {
            if (!numeric(left) || !numeric(right))
                fail(op, "Ordering requires numeric operands");

            return Type::Boolean;
        }

        fail(op, "Unknown binary operation");
    }

    Type expression() {
        auto left = operand();

        while (oneOf({"NE","EQ","LT","LE","GT","GE"})) {
            auto op = take();
            auto right = operand();
            left = binary(op, left, right);
            emitBinary(op);
        }

        return left;
    }

    Type operand() {
        auto left = term();

        while (oneOf({"plus","min","or"})) {
            auto op = take();
            auto right = term();
            left = binary(op, left, right);
            emitBinary(op);
        }

        return left;
    }

    Type term() {
        auto left = factor();

        while (oneOf({"mult","div","and"})) {
            auto op = take();
            auto right = factor();
            left = binary(op, left, right);
            emitBinary(op);
        }

        return left;
    }

    Type factor() {
        if (kind(TableKind::Identifier)) {
            auto token = take();
            auto index = lookup(token);

            const auto& symbol = result_.symbols[index];

            if (!symbol.initialized)
                fail(token, "Uninitialized identifier: " + token.text);

            generator_.emit(
                OpCode::Load,
                generator_.variable(token.text)
            );

            return symbol.type;
        }

        if (kind(TableKind::Number)) {
            auto token = take();

            // Reuse the lexer's numeric conversion.
            auto lex = Lexer{}.scan(token.text);

            if (!lex.ok() || lex.numbers.empty())
                fail(token, "Invalid numeric literal");

            const auto& value = lex.numbers.front().value;

            std::visit([&](auto number) {
                generator_.constant(number);
            }, value);

            return std::holds_alternative<double>(value)
                ? Type::Real : Type::Integer;
        }

        if (kind(TableKind::Boolean)) {
            auto token = take();
            generator_.constant(token.text == "true");
            return Type::Boolean;
        }

        if (at("~")) {
            auto op = take();

            if (factor() != Type::Boolean)
                fail(op, "Negation requires Boolean operand");

            generator_.emit(OpCode::Not);

            return Type::Boolean;
        }

        if (accept("(")) {
            auto type = expression();
            expect(")");
            return type;
        }

        fail(tokens_.at(pos_), "Invalid expression");
    }
};

}

SemanticResult SemanticAnalyzer::analyze(
    const std::vector<Token>& tokens
) const {
    // Protect the semantic pass from invalid syntax.
    const auto syntax = Parser{}.parse(tokens);

    if (!syntax.ok()) {
        SemanticResult result;
        result.errors = syntax.errors;
        return result;
    }

    return SemanticPass(tokens).run();
}

}