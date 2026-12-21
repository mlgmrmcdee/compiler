#include "bytecode.hpp"
#include "lexer.hpp"
#include "semantic.hpp"

#include <cstdint>
#include <iostream>
#include <string_view>
#include <vector>

int main() {
    int failed = 0;
    const auto check = [&](bool good, std::string_view label) {
        std::cout << (good ? "[PASS] " : "[FAIL] ") << label << '\n';
        if (!good) ++failed;
    };
    mc::PolizProgram p;
    p.variables = {"x"};
    p.code = {
        {mc::OpCode::PushAddress, 0, std::int64_t{0}},
        {mc::OpCode::PushConstant, 0, std::int64_t{5}},
        {mc::OpCode::Store, 0, std::int64_t{0}},
        {mc::OpCode::PushConstant, 0, true},
        {mc::OpCode::PushConstant, 0, 1.0},
        {mc::OpCode::PushLabel, 6, std::int64_t{0}},
        {mc::OpCode::Halt, 0, std::int64_t{0}}
    };
    const auto e = mc::encodeBytecode(p);
    check(e.size() == 7, "All instructions");
    check(e[0].bytes == std::vector<std::uint8_t>({2,0,0,0,0}),
          "Address is little-endian uint32");
    check(e[1].bytes == std::vector<std::uint8_t>(
          {1,0,5,0,0,0,0,0,0,0}), "Int64 constant");
    check(e[2].bytes == std::vector<std::uint8_t>({4}),
          "Store opcode");
    check(e[3].bytes == std::vector<std::uint8_t>({1,2,1}),
          "Boolean constant");
    check(e[4].bytes == std::vector<std::uint8_t>(
          {1,1,0,0,0,0,0,0,240,63}), "IEEE754 double");
    check(e[5].bytes == std::vector<std::uint8_t>({20,6,0,0,0}),
          "Label instruction index");
    check(e[6].bytes == std::vector<std::uint8_t>({23}),
          "Halt opcode");
    check(e[0].byteOffset == 0 && e[1].byteOffset == 5 &&
          e[2].byteOffset == 15 && e[3].byteOffset == 16 &&
          e[4].byteOffset == 19, "Byte offsets");
    check(mc::formatBytecode(p).find(
          "00000001 00000000 00000101") != std::string::npos,
          "Binary representation");
    const auto lex = mc::Lexer{}.scan("{x:#;x as 2 plus 3;write(x);}");
    check(lex.ok(), "Lexer accepts example");
    if (lex.ok()) {
        const auto sem = mc::SemanticAnalyzer{}.analyze(lex.tokens);
        check(sem.ok(), "Semantic accepts example");
        if (sem.ok()) {
            const auto bytecode = mc::encodeBytecode(sem.poliz);
            check(bytecode.size() == sem.poliz.code.size(),
                  "POLIZ and bytecode same instruction count");
            check(!bytecode.empty() &&
                  bytecode.back().bytes == std::vector<std::uint8_t>({23}),
                  "Compiled bytecode ends with HALT");
        }
    }
    std::cout << "Failed: " << failed << '\n';
    return failed ? 1 : 0;
}
