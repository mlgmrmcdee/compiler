#pragma once
#include "poliz.hpp"
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace mc {
struct EncodedInstruction {
    std::size_t instructionIndex;
    std::size_t byteOffset;
    std::vector<std::uint8_t> bytes;
};
std::vector<EncodedInstruction> encodeBytecode(const PolizProgram& program);
std::string formatBytecode(const PolizProgram& program);
}
