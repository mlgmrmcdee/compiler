#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace mc {

using Value = std::variant<std::int64_t, double, bool>;

enum class OpCode {
    PushConstant,
    PushAddress,
    Load,
    Store,
    Add,
    Subtract,
    Multiply,
    Divide,
    And,
    Or,
    Not,
    Equal,
    NotEqual,
    Less,
    LessEqual,
    Greater,
    GreaterEqual,
    Read,
    Write,
    PushLabel,
    Jump,
    JumpFalse,
    Halt
};

struct Instruction {
    OpCode op;
    std::size_t operand = 0;
    Value value = std::int64_t{0};
};

struct PolizProgram {
    std::vector<Instruction> code;
    std::vector<std::string> variables;
};

std::string_view opName(OpCode op);

std::string formatInstruction(
    const PolizProgram& program,
    const Instruction& instruction
);

std::string formatPoliz(const PolizProgram& program);

class PolizGenerator {
public:
    std::size_t variable(std::string_view name);

    std::size_t temporary();

    std::size_t position() const;

    void emit(OpCode op, std::size_t operand = 0);

    void constant(Value value);

    std::size_t jump(OpCode op);

    void patch(std::size_t position, std::size_t target);

    PolizProgram finish() const;

private:
    PolizProgram program_;
    std::size_t temporaryCount_ = 0;
};

}