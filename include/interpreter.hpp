#pragma once

#include "semantic.hpp"

#include <iosfwd>
#include <optional>

namespace mc {

struct RuntimeError {
    std::size_t instruction;
    std::string message;
};

struct RuntimeResult {
    std::vector<std::optional<Value>> memory;
    std::vector<Value> output;
    std::optional<RuntimeError> error;
    std::size_t steps = 0;

    bool ok() const {
        return !error.has_value();
    }
};

std::string formatValue(const Value& value);

class Interpreter {
public:
    RuntimeResult execute(
        const SemanticResult& compiled,
        std::istream& input,
        std::ostream& output,
        std::size_t maxSteps = 1000000
    ) const;
};

}