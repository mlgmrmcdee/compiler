#include "bytecode.hpp"
#include <bit>
#include <bitset>
#include <cstdint>
#include <iomanip>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <variant>

namespace mc {
namespace {
void appendU32(std::vector<std::uint8_t>& out, std::size_t value) {
    if (value > std::numeric_limits<std::uint32_t>::max())
        throw std::overflow_error("Bytecode operand exceeds 32 bits");
    const auto n = static_cast<std::uint32_t>(value);
    for (unsigned shift = 0; shift < 32; shift += 8)
        out.push_back(static_cast<std::uint8_t>((n >> shift) & 0xFFu));
}
void appendU64(std::vector<std::uint8_t>& out, std::uint64_t value) {
    for (unsigned shift = 0; shift < 64; shift += 8)
        out.push_back(static_cast<std::uint8_t>((value >> shift) & 0xFFu));
}
std::vector<std::uint8_t> encodeInstruction(const Instruction& instruction) {
    const auto opcode = static_cast<unsigned>(instruction.op);
    if (opcode > static_cast<unsigned>(OpCode::Halt))
        throw std::invalid_argument("Unknown bytecode operation");
    // v1: byte = OpCode ordinal + 1 (0x01..0x17).
    std::vector<std::uint8_t> bytes{
        static_cast<std::uint8_t>(opcode + 1u)
    };
    switch (instruction.op) {
    case OpCode::PushConstant:
        std::visit([&](auto value) {
            using T = decltype(value);
            if constexpr (std::is_same_v<T, std::int64_t>) {
                bytes.push_back(0);
                appendU64(bytes, std::bit_cast<std::uint64_t>(value));
            } else if constexpr (std::is_same_v<T, double>) {
                bytes.push_back(1);
                appendU64(bytes, std::bit_cast<std::uint64_t>(value));
            } else {
                bytes.push_back(2);
                bytes.push_back(value ? 1 : 0);
            }
        }, instruction.value);
        break;
    case OpCode::PushAddress:
    case OpCode::Load:
    case OpCode::PushLabel:
        appendU32(bytes, instruction.operand);
        break;
    default:
        break;
    }
    return bytes;
}
} // namespace

std::vector<EncodedInstruction> encodeBytecode(
    const PolizProgram& program
) {
    std::vector<EncodedInstruction> result;
    result.reserve(program.code.size());
    std::size_t offset = 0;
    for (std::size_t i = 0; i < program.code.size(); ++i) {
        auto bytes = encodeInstruction(program.code[i]);
        if (bytes.size() > std::numeric_limits<std::size_t>::max() - offset)
            throw std::overflow_error("Bytecode size overflow");
        result.push_back({i, offset, std::move(bytes)});
        offset += result.back().bytes.size();
    }
    return result;
}

std::string formatBytecode(const PolizProgram& program) {
    std::ostringstream out;
    for (const auto& item : encodeBytecode(program)) {
        out << std::setw(4) << item.instructionIndex
            << " | " << std::setw(6) << item.byteOffset
            << " | " << formatInstruction(
                program, program.code[item.instructionIndex]
            ) << " | ";
        for (std::size_t i = 0; i < item.bytes.size(); ++i) {
            if (i) out << ' ';
            out << std::bitset<8>(item.bytes[i]).to_string();
        }
        out << '\n';
    }
    return out.str();
}
}
