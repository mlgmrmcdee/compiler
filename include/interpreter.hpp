#pragma once

#include "semantic.hpp"

#include <iosfwd>
#include <optional>
#include <functional>

namespace mc {

struct RuntimeError {
    std::size_t instruction;
    std::string message;
};

struct TraceStep {
    std::size_t step;
    std::size_t instruction;
    std::string operation;
    std::string stack;
    std::string memory;
    std::string output;
};

using TraceCallback =
    std::function<void(const TraceStep&)>;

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
        std::size_t maxSteps = 1000000,
        TraceCallback trace = {}
    ) const;
};

}