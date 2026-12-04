#include "poliz.hpp"

#include <iomanip>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <type_traits>

namespace mc {

std::string_view opName(OpCode op) {
    switch (op) {
    case OpCode::PushConstant: return "CONST";
    case OpCode::PushAddress: return "ADDR";
    case OpCode::Load: return "LOAD";
    case OpCode::Store: return "as";
    case OpCode::Add: return "plus";
    case OpCode::Subtract: return "min";
    case OpCode::Multiply: return "mult";
    case OpCode::Divide: return "div";
    case OpCode::And: return "and";
    case OpCode::Or: return "or";
    case OpCode::Not: return "~";
    case OpCode::Equal: return "EQ";
    case OpCode::NotEqual: return "NE";
    case OpCode::Less: return "LT";
    case OpCode::LessEqual: return "LE";
    case OpCode::Greater: return "GT";
    case OpCode::GreaterEqual: return "GE";
    case OpCode::Read: return "READ";
    case OpCode::Write: return "WRITE";
    case OpCode::PushLabel: return "LABEL";
    case OpCode::Jump: return "BP";
    case OpCode::JumpFalse: return "UPL";
    case OpCode::Halt: return "HALT";
    }

    return "?";
}

std::string formatInstruction(
    const PolizProgram& program,
    const Instruction& instruction
) {
    std::ostringstream out;

    switch (instruction.op) {
    case OpCode::PushConstant:
        std::visit([&](auto value) {
            using T = decltype(value);

            if constexpr (std::is_same_v<T, bool>) {
                out << (value ? "true" : "false");
            } else if constexpr (std::is_same_v<T, double>) {
                out << std::setprecision(
                    std::numeric_limits<double>::max_digits10
                ) << value;
            } else {
                out << value;
            }
        }, instruction.value);
        break;

    case OpCode::PushAddress:
        out << '&' << program.variables.at(instruction.operand);
        break;

    case OpCode::Load:
        out << program.variables.at(instruction.operand);
        break;

    case OpCode::PushLabel:
        out << 'L' << instruction.operand;
        break;

    default:
        out << opName(instruction.op);
        break;
    }

    return out.str();
}

std::string formatPoliz(const PolizProgram& program) {
    std::ostringstream out;

    for (std::size_t i = 0; i < program.code.size(); ++i) {
        out << std::setw(4) << i << " | "
            << formatInstruction(program, program.code[i])
            << '\n';
    }

    return out.str();
}

std::size_t PolizGenerator::variable(std::string_view name) {
    for (std::size_t i = 0; i < program_.variables.size(); ++i) {
        if (program_.variables[i] == name)
            return i;
    }

    program_.variables.emplace_back(name);
    return program_.variables.size() - 1;
}

std::size_t PolizGenerator::temporary() {
    return variable(
        "$limit" + std::to_string(++temporaryCount_)
    );
}

std::size_t PolizGenerator::position() const {
    return program_.code.size();
}

void PolizGenerator::emit(OpCode op, std::size_t operand) {
    program_.code.push_back({
        op, operand, std::int64_t{0}
    });
}

void PolizGenerator::constant(Value value) {
    program_.code.push_back({
        OpCode::PushConstant, 0, value
    });
}

std::size_t PolizGenerator::jump(OpCode op) {
    if (op != OpCode::Jump && op != OpCode::JumpFalse)
        throw std::logic_error("Invalid jump opcode");

    auto label = position();

    emit(
        OpCode::PushLabel,
        std::numeric_limits<std::size_t>::max()
    );

    emit(op);

    return label;
}

void PolizGenerator::patch(
    std::size_t position,
    std::size_t target
) {
    auto& instruction = program_.code.at(position);

    if (instruction.op != OpCode::PushLabel)
        throw std::logic_error("Invalid patch position");

    instruction.operand = target;
}

PolizProgram PolizGenerator::finish() const {
    for (const auto& instruction : program_.code) {
        if (instruction.op == OpCode::PushLabel &&
            instruction.operand >= program_.code.size()) {
            throw std::logic_error("Unresolved POLIZ label");
        }
    }

    return program_;
}

}