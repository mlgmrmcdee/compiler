#pragma once

#include "lexer.hpp"
#include "poliz.hpp"

namespace mc {

enum class ValueType {
    Integer,
    Real,
    Boolean
};

std::string_view typeName(ValueType type);

struct Symbol {
    std::string name;
    ValueType type;
    bool initialized = false;
};

struct SemanticResult {
    std::vector<Symbol> symbols;
    PolizProgram poliz;
    std::vector<Diagnostic> errors;

    bool ok() const {
        return errors.empty();
    }
};

class SemanticAnalyzer {
public:
    SemanticResult analyze(const std::vector<Token>& tokens) const;
};

}