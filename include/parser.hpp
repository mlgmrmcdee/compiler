#pragma once

#include "lexer.hpp"

namespace mc {

struct ParserResult {
    std::vector<Diagnostic> errors;

    bool ok() const {
        return errors.empty();
    }
};

class Parser {
public:
    ParserResult parse(const std::vector<Token>& tokens) const;
};

}