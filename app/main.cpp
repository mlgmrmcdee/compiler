#include "lexer.hpp"
#include "parser.hpp"
#include "semantic.hpp"
#include "interpreter.hpp"
#include "bytecode.hpp"

#include <fstream>
#include <iostream>
#include <sstream>

int main(int argc, char* argv[]) {
    std::cout << "Compiler 321411\nVersion 0.9.0\n\n";

    std::string source = R"({
    x, y : #;
    z : @;
    flag : &;
    ! Example program !
    x as 101B;
    y as 17O;
    z as 1.25E+2;
    flag as x LT y;
    if flag then
        write(x, y, z)
    else
        write(flag);
})";

    if (argc > 1) {
        std::ifstream file(argv[1], std::ios::binary);

        if (!file) {
            std::cerr << "Cannot open source file\n";
            return 1;
        }

        std::ostringstream buffer;
        buffer << file.rdbuf();
        source = buffer.str();
    }

    std::cout << "SOURCE:\n" << source << "\n\n";

    const auto lexical = mc::Lexer{}.scan(source);

    std::cout << "TW - Keywords:\n";

    for (std::size_t i = 0; i < mc::TW.size(); ++i) {
        std::cout << i + 1 << ". " << mc::TW[i] << '\n';
    }

    std::cout << "\nTL - Separators:\n";

    for (std::size_t i = 0; i < mc::TL.size(); ++i) {
        std::cout << i + 1 << ". " << mc::TL[i] << '\n';
    }

    std::cout << "\nTN - Numbers:\n";

    for (std::size_t i = 0; i < lexical.numbers.size(); ++i) {
        const auto& n = lexical.numbers[i];

        std::cout << i + 1 << ". " << n.text << " = ";

        std::visit([](auto value) {
            std::cout << value;
        }, n.value);

        std::cout << '\n';
    }

    std::cout << "\nTI - Identifiers:\n";

    for (std::size_t i = 0; i < lexical.identifiers.size(); ++i) {
        std::cout << i + 1 << ". "
                  << lexical.identifiers[i] << '\n';
    }

    std::cout << "\nTOKENS:\n";

    for (const auto& t : lexical.tokens) {
        std::cout << '(' << static_cast<int>(t.table)
                  << ',' << t.index << ") "
                  << t.text << " [" << t.line << ':'
                  << t.column << "]\n";
    }

    if (!lexical.ok()) {
        for (const auto& e : lexical.errors) {
            std::cerr << "Lexical error ["
                      << e.line << ':' << e.column
                      << "]: " << e.message << '\n';
        }

        std::cout << "\nLexical analysis failed.\n";
        return 1;
    }

    std::cout << "\nLexical analysis completed successfully.\n";

    const auto syntax = mc::Parser{}.parse(lexical.tokens);

    if (!syntax.ok()) {
        for (const auto& e : syntax.errors) {
            std::cerr << "Syntax error ["
                      << e.line << ':' << e.column
                      << "]: " << e.message << '\n';
        }

        std::cout << "\nSyntax analysis failed.\n";
        return 2;
    }

    std::cout << "Syntax analysis completed successfully.\n";
    const auto semantic =
        mc::SemanticAnalyzer{}.analyze(lexical.tokens);

    std::cout << "\nSYMBOL TABLE:\n";

    for (const auto& symbol : semantic.symbols) {
        std::cout << symbol.name << " | "
                  << mc::typeName(symbol.type) << " | "
                  << (symbol.initialized
                      ? "initialized"
                      : "not definitely initialized")
                  << '\n';
    }

    if (!semantic.ok()) {
        for (const auto& e : semantic.errors) {
            std::cerr << "Semantic error ["
                      << e.line << ':' << e.column
                      << "]: " << e.message << '\n';
        }

        std::cout << "\nSemantic analysis failed.\n";
        return 3;
    }

    std::cout << "\nSemantic analysis completed successfully.\n";
    std::cout << "\nPOLIZ:\n";
    std::cout << mc::formatPoliz(semantic.poliz);

    std::cout << "\nPOLIZ generation completed successfully.\n";
    std::cout << "\nMACHINE CODE:\n";
    std::cout << mc::formatBytecode(semantic.poliz);
    std::cout << "\nBytecode generation completed successfully.\n";
    if (argc > 2 && std::string_view(argv[2]) == "--analyze") {
        std::cout << "\nAnalysis completed successfully.\n";
        return 0;
    }

    std::cout << "\nPROGRAM EXECUTION:\n";

    constexpr std::size_t traceLimit = 2000;

    std::vector<mc::TraceStep> trace;
    trace.reserve(traceLimit);

    bool traceTruncated = false;
    std::size_t traceBytes = 0;

    const auto runtime = mc::Interpreter{}.execute(
        semantic,
        std::cin,
        std::cout,
        1000000,
        [&](const mc::TraceStep& step) {
            const auto bytes =
                step.operation.size() +
                step.stack.size() +
                step.memory.size() +
                step.output.size() + 100;

            if (traceTruncated ||
                trace.size() >= traceLimit ||
                traceBytes + bytes > 2000000) {
                traceTruncated = true;
                return;
            }

            trace.push_back(step);
            traceBytes += bytes;
        }
    );

    std::cout << "\nEXECUTION TRACE:\n";

    for (const auto& step : trace) {
        std::cout
            << step.step << " | "
            << step.instruction << " | "
            << step.operation << " | "
            << step.stack << " | "
            << step.memory << " | "
            << step.output << '\n';
    }

    if (traceTruncated)
        std::cout << "TRACE LIMIT REACHED\n";

    if (!runtime.ok()) {
        std::cerr << "Runtime error at instruction "
                  << runtime.error->instruction
                  << ": " << runtime.error->message << '\n';

        std::cout << "\nProgram execution failed.\n";
        return 4;
    }

    std::cout << "\nFINAL VARIABLE VALUES:\n";

    for (std::size_t i = 0;
         i < semantic.poliz.variables.size(); ++i) {

        const auto& name = semantic.poliz.variables[i];

        if (name.starts_with("$"))
            continue;

        std::cout << name << " = ";

        if (runtime.memory[i].has_value())
            std::cout << mc::formatValue(*runtime.memory[i]);
        else
            std::cout << "<uninitialized>";

        std::cout << '\n';
    }

    std::cout << "\nExecuted instructions: "
              << runtime.steps << '\n';

    std::cout << "Program execution completed successfully.\n";

    return 0;
}