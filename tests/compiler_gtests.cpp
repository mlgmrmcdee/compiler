#include <gtest/gtest.h>

#include "lexer.hpp"
#include "parser.hpp"
#include "semantic.hpp"
#include "interpreter.hpp"

#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace {

enum class Stage {
    Success,
    Lexical,
    Syntax,
    Semantic,
    Runtime
};

struct Result {
    Stage stage = Stage::Success;

    std::string output;
    std::string error;

    std::size_t steps = 0;

    std::vector<mc::TraceStep> trace;
};

Result run(
    std::string_view source,
    std::string_view input = "",
    std::size_t maxSteps = 100000
) {
    Result result;

    const auto lexical =
        mc::Lexer{}.scan(source);

    if (!lexical.ok()) {
        result.stage = Stage::Lexical;
        result.error = lexical.errors.front().message;
        return result;
    }

    const auto syntax =
        mc::Parser{}.parse(lexical.tokens);

    if (!syntax.ok()) {
        result.stage = Stage::Syntax;
        result.error = syntax.errors.front().message;
        return result;
    }

    const auto semantic =
        mc::SemanticAnalyzer{}.analyze(lexical.tokens);

    if (!semantic.ok()) {
        result.stage = Stage::Semantic;
        result.error = semantic.errors.front().message;
        return result;
    }

    std::istringstream in{std::string(input)};
    std::ostringstream out;

    const auto runtime =
        mc::Interpreter{}.execute(
            semantic,
            in,
            out,
            maxSteps,
            [&](const mc::TraceStep& step) {
                result.trace.push_back(step);
            }
        );

    result.output = out.str();
    result.steps = runtime.steps;

    if (!runtime.ok()) {
        result.stage = Stage::Runtime;
        result.error = runtime.error->message;
    }

    return result;
}

void expectOutput(
    std::string_view source,
    std::string_view expected,
    std::string_view input = ""
) {
    const auto result = run(source, input);

    ASSERT_EQ(result.stage, Stage::Success)
        << result.error;

    EXPECT_EQ(result.output, expected);
}

void expectError(
    std::string_view source,
    Stage stage,
    std::string_view input = ""
) {
    const auto result = run(source, input);

    EXPECT_EQ(result.stage, stage)
        << result.error;

    EXPECT_FALSE(result.error.empty());
}

}

// ==========================================
// Lexical analysis
// ==========================================

TEST(Lexical, ReservedWordTable) {
    const std::vector<std::string_view> expected = {
        "#", "@", "&", "if", "then", "else",
        "for", "to", "do", "while", "read", "write"
    };

    ASSERT_EQ(mc::TW.size(), expected.size());

    for (std::size_t i = 0; i < expected.size(); ++i)
        EXPECT_EQ(mc::TW[i], expected[i]);
}

TEST(Lexical, SeparatorTable) {
    const std::vector<std::string_view> expected = {
        "NE", "EQ", "LT", "LE", "GT", "GE",
        "plus", "min", "or", "mult", "div", "and",
        "as", "~", "{", ";", "}", ":",
        "(", ",", ")", "!"
    };

    ASSERT_EQ(mc::TL.size(), expected.size());

    for (std::size_t i = 0; i < expected.size(); ++i)
        EXPECT_EQ(mc::TL[i], expected[i]);
}

TEST(Lexical, NumberSystems) {
    expectOutput(
        "{ write(101B, 17O, 25D, 1AH); }",
        "5\n15\n25\n26\n"
    );
}

TEST(Lexical, LowercaseSuffixes) {
    expectOutput(
        "{ write(101b, 17o, 25d, 1ah); }",
        "5\n15\n25\n26\n"
    );
}

TEST(Lexical, RealNumbers) {
    expectOutput(
        "{ write(.5, 1.25, 2E2, 5E-1); }",
        "0.5\n1.25\n200\n0.5\n"
    );
}

TEST(Lexical, InvalidBinary) {
    expectError(
        "{ write(102B); }",
        Stage::Lexical
    );
}

TEST(Lexical, InvalidOctal) {
    expectError(
        "{ write(89O); }",
        Stage::Lexical
    );
}

TEST(Lexical, InvalidDecimal) {
    expectError(
        "{ write(12AD); }",
        Stage::Lexical
    );
}

TEST(Lexical, InvalidHexadecimal) {
    expectError(
        "{ write(1GH); }",
        Stage::Lexical
    );
}

TEST(Lexical, InvalidExponent) {
    expectError(
        "{ write(12E+); }",
        Stage::Lexical
    );
}

TEST(Lexical, InvalidReal) {
    expectError(
        "{ write(1.2.3); }",
        Stage::Lexical
    );
}

TEST(Lexical, UnknownCharacter) {
    expectError(
        "{ write($); }",
        Stage::Lexical
    );
}

TEST(Lexical, UnclosedComment) {
    expectError(
        "{ ! unclosed }",
        Stage::Lexical
    );
}

TEST(Lexical, Comments) {
    expectOutput(
        "{ ! ignored @@@ ! write(42); }",
        "42\n"
    );
}

TEST(Lexical, IntegerLiteralOverflow) {
    expectError(
        "{ write(9223372036854775808); }",
        Stage::Lexical
    );
}

TEST(Lexical, RealLiteralOverflow) {
    expectError(
        "{ write(1E999); }",
        Stage::Lexical
    );
}

TEST(Lexical, IdentifierDeduplication) {
    const auto result =
        mc::Lexer{}.scan("x x y x y");

    ASSERT_TRUE(result.ok());

    ASSERT_EQ(result.identifiers.size(), 2u);
    EXPECT_EQ(result.identifiers[0], "x");
    EXPECT_EQ(result.identifiers[1], "y");

    ASSERT_EQ(result.tokens.size(), 5u);

    EXPECT_EQ(result.tokens[0].index, 1u);
    EXPECT_EQ(result.tokens[1].index, 1u);
    EXPECT_EQ(result.tokens[2].index, 2u);
}

TEST(Lexical, NumberDeduplication) {
    const auto result =
        mc::Lexer{}.scan("10 10 1010B 10");

    ASSERT_TRUE(result.ok());

    EXPECT_EQ(result.numbers.size(), 2u);
    ASSERT_EQ(result.tokens.size(), 4u);

    EXPECT_EQ(result.tokens[0].index, 1u);
    EXPECT_EQ(result.tokens[1].index, 1u);
    EXPECT_EQ(result.tokens[2].index, 2u);
}

TEST(Lexical, WindowsNewlines) {
    const auto result =
        mc::Lexer{}.scan("x\r\n  y");

    ASSERT_TRUE(result.ok());
    ASSERT_EQ(result.tokens.size(), 3u);

    EXPECT_EQ(result.tokens[2].line, 2u);
    EXPECT_EQ(result.tokens[2].column, 3u);
}

TEST(Lexical, Utf8Bom) {
    expectOutput(
        "\xEF\xBB\xBF{ write(1); }",
        "1\n"
    );
}

// ==========================================
// Syntax analysis
// ==========================================

TEST(Syntax, EmptyProgram) {
    expectOutput("{}", "");
}

TEST(Syntax, MissingOpeningBrace) {
    expectError(
        "write(1); }",
        Stage::Syntax
    );
}

TEST(Syntax, MissingClosingBrace) {
    expectError(
        "{ write(1);",
        Stage::Syntax
    );
}

TEST(Syntax, MissingSemicolon) {
    expectError(
        "{ write(1) }",
        Stage::Syntax
    );
}

TEST(Syntax, MissingParenthesis) {
    expectError(
        "{ write(1; }",
        Stage::Syntax
    );
}

TEST(Syntax, MissingOperand) {
    expectError(
        "{ write(1 plus); }",
        Stage::Syntax
    );
}

TEST(Syntax, MissingThen) {
    expectError(
        "{ if true write(1); }",
        Stage::Syntax
    );
}

TEST(Syntax, MissingDo) {
    expectError(
        "{ while true write(1); }",
        Stage::Syntax
    );
}

TEST(Syntax, InvalidDeclaration) {
    expectError(
        "{ x : integer; }",
        Stage::Syntax
    );
}

TEST(Syntax, ExtraTokens) {
    expectError(
        "{} write(1);",
        Stage::Syntax
    );
}

TEST(Syntax, CompoundColon) {
    expectOutput(
        "{ x : #; x as 1: x as x plus 1; write(x); }",
        "2\n"
    );
}

TEST(Syntax, CompoundNewline) {
    expectOutput(
        "{ x : #;\n"
        "x as 1\n"
        "x as x plus 1;\n"
        "write(x);\n}",
        "2\n"
    );
}

// ==========================================
// Semantic analysis
// ==========================================

TEST(Semantic, DuplicateDeclaration) {
    expectError(
        "{ x : #; x : @; }",
        Stage::Semantic
    );
}

TEST(Semantic, UndeclaredVariable) {
    expectError(
        "{ x as 1; }",
        Stage::Semantic
    );
}

TEST(Semantic, UninitializedVariable) {
    expectError(
        "{ x : #; write(x); }",
        Stage::Semantic
    );
}

TEST(Semantic, WideningConversion) {
    expectOutput(
        "{ x : @; x as 5; write(x); }",
        "5\n"
    );
}

TEST(Semantic, NarrowingConversion) {
    expectError(
        "{ x : #; x as 1.5; }",
        Stage::Semantic
    );
}

TEST(Semantic, BooleanAssignmentMismatch) {
    expectError(
        "{ x : &; x as 1; }",
        Stage::Semantic
    );
}

TEST(Semantic, BooleanArithmetic) {
    expectError(
        "{ write(true plus false); }",
        Stage::Semantic
    );
}

TEST(Semantic, NumericLogicalOperation) {
    expectError(
        "{ write(1 and 2); }",
        Stage::Semantic
    );
}

TEST(Semantic, NumericNegation) {
    expectError(
        "{ write(~1); }",
        Stage::Semantic
    );
}

TEST(Semantic, InvalidComparison) {
    expectError(
        "{ write(true LT false); }",
        Stage::Semantic
    );
}

TEST(Semantic, MixedComparison) {
    expectError(
        "{ write(true EQ 1); }",
        Stage::Semantic
    );
}

TEST(Semantic, InvalidIfCondition) {
    expectError(
        "{ if 1 then write(1); }",
        Stage::Semantic
    );
}

TEST(Semantic, InvalidWhileCondition) {
    expectError(
        "{ while 1 do write(1); }",
        Stage::Semantic
    );
}

TEST(Semantic, InvalidForCounter) {
    expectError(
        "{ i : @; for i as 1 to 5 do write(i); }",
        Stage::Semantic
    );
}

TEST(Semantic, InvalidForLimit) {
    expectError(
        "{ i : #; for i as 1 to 5.5 do write(i); }",
        Stage::Semantic
    );
}

TEST(Semantic, BothBranchesInitialize) {
    expectOutput(
        "{ x : #;"
        "if true then x as 1 else x as 2;"
        "write(x); }",
        "1\n"
    );
}

TEST(Semantic, OnlyOneBranchInitializes) {
    expectError(
        "{ x : #;"
        "if true then x as 1;"
        "write(x); }",
        Stage::Semantic
    );
}

TEST(Semantic, LoopMayNotExecute) {
    expectError(
        "{ x : #;"
        "while false do x as 1;"
        "write(x); }",
        Stage::Semantic
    );
}

// ==========================================
// Execution
// ==========================================

TEST(Execution, Addition) {
    expectOutput("{ write(2 plus 3); }", "5\n");
}

TEST(Execution, Subtraction) {
    expectOutput("{ write(2 min 5); }", "-3\n");
}

TEST(Execution, Multiplication) {
    expectOutput("{ write(6 mult 7); }", "42\n");
}

TEST(Execution, IntegerDivision) {
    expectOutput("{ write(10 div 3); }", "3\n");
}

TEST(Execution, RealDivision) {
    expectOutput("{ write(5.0 div 2); }", "2.5\n");
}

TEST(Execution, OperatorPrecedence) {
    expectOutput(
        "{ write(2 plus 3 mult 4); }",
        "14\n"
    );
}

TEST(Execution, Parentheses) {
    expectOutput(
        "{ write((2 plus 3) mult 4); }",
        "20\n"
    );
}

TEST(Execution, LeftAssociativity) {
    expectOutput(
        "{ write(10 min 3 min 2); }",
        "5\n"
    );
}

TEST(Execution, LogicalOperations) {
    expectOutput(
        "{ write(true and false,"
        "true or false, ~false); }",
        "false\ntrue\ntrue\n"
    );
}

TEST(Execution, AllRelations) {
    expectOutput(
        "{ write(1 NE 2, 1 EQ 1,"
        "1 LT 2, 1 LE 1, 2 GT 1, 2 GE 2); }",
        "true\ntrue\ntrue\ntrue\ntrue\ntrue\n"
    );
}

TEST(Execution, BooleanEquality) {
    expectOutput(
        "{ write(true EQ true, true NE false); }",
        "true\ntrue\n"
    );
}

TEST(Execution, ExactMixedComparison) {
    expectOutput(
        "{ write(9007199254740993 "
        "GT 9007199254740992.0); }",
        "true\n"
    );
}

TEST(Execution, IfTrue) {
    expectOutput(
        "{ if true then write(1) else write(2); }",
        "1\n"
    );
}

TEST(Execution, IfFalse) {
    expectOutput(
        "{ if false then write(1) else write(2); }",
        "2\n"
    );
}

TEST(Execution, IfWithoutElse) {
    expectOutput(
        "{ if false then write(1); write(2); }",
        "2\n"
    );
}

TEST(Execution, NestedIf) {
    expectOutput(
        "{ if true then if false then write(1)"
        " else write(2); }",
        "2\n"
    );
}

TEST(Execution, ForLoop) {
    expectOutput(
        "{ i : #;"
        "for i as 1 to 3 do write(i); }",
        "1\n2\n3\n"
    );
}

TEST(Execution, EmptyForLoop) {
    expectOutput(
        "{ i : #;"
        "for i as 5 to 3 do write(i); }",
        ""
    );
}

TEST(Execution, SingleForIteration) {
    expectOutput(
        "{ i : #;"
        "for i as 3 to 3 do write(i); }",
        "3\n"
    );
}

TEST(Execution, WhileLoop) {
    expectOutput(
        "{ x : #; x as 3;"
        "while x GT 0 do write(x):"
        "x as x min 1; }",
        "3\n2\n1\n"
    );
}

TEST(Execution, EmptyWhileLoop) {
    expectOutput(
        "{ while false do write(1); }",
        ""
    );
}

TEST(Execution, ReadInteger) {
    expectOutput(
        "{ x : #; read(x); write(x); }",
        "-42\n",
        "-42"
    );
}

TEST(Execution, ReadReal) {
    expectOutput(
        "{ x : @; read(x); write(x); }",
        "2.5\n",
        "2.5"
    );
}

TEST(Execution, ReadBoolean) {
    expectOutput(
        "{ x : &; read(x); write(x); }",
        "true\n",
        "true"
    );
}

TEST(Execution, MultipleInput) {
    expectOutput(
        "{ a,b : #; read(a,b); write(a plus b); }",
        "15\n",
        "7 8"
    );
}

TEST(Execution, Factorial) {
    expectOutput(
        "{ n,i,f : #;"
        "read(n); f as 1;"
        "for i as 1 to n do f as f mult i;"
        "write(f); }",
        "120\n",
        "5"
    );
}

TEST(Execution, GreatestCommonDivisor) {
    expectOutput(
        "{ a,b : #; read(a,b);"
        "while a NE b do"
        " if a GT b then a as a min b"
        " else b as b min a;"
        "write(a); }",
        "6\n",
        "48 18"
    );
}

TEST(Execution, ForLimitEvaluatedOnce) {
    expectOutput(
        "{ i,n : #; n as 3;"
        "for i as 1 to n do"
        " write(i): n as 1; }",
        "1\n2\n3\n"
    );
}

// ==========================================
// Runtime errors
// ==========================================

TEST(Runtime, IntegerDivisionByZero) {
    expectError(
        "{ write(1 div 0); }",
        Stage::Runtime
    );
}

TEST(Runtime, RealDivisionByZero) {
    expectError(
        "{ write(1.0 div 0.0); }",
        Stage::Runtime
    );
}

TEST(Runtime, AdditionOverflow) {
    expectError(
        "{ write(9223372036854775807 plus 1); }",
        Stage::Runtime
    );
}

TEST(Runtime, SubtractionOverflow) {
    expectError(
        "{ write(0 min 9223372036854775807 min 2); }",
        Stage::Runtime
    );
}

TEST(Runtime, MultiplicationOverflow) {
    expectError(
        "{ write(9223372036854775807 mult 2); }",
        Stage::Runtime
    );
}

TEST(Runtime, RealOverflow) {
    expectError(
        "{ write(1E308 mult 1E308); }",
        Stage::Runtime
    );
}

TEST(Runtime, InvalidIntegerInput) {
    expectError(
        "{ x : #; read(x); }",
        Stage::Runtime,
        "abc"
    );
}

TEST(Runtime, InvalidRealInput) {
    expectError(
        "{ x : @; read(x); }",
        Stage::Runtime,
        "abc"
    );
}

TEST(Runtime, InvalidBooleanInput) {
    expectError(
        "{ x : &; read(x); }",
        Stage::Runtime,
        "maybe"
    );
}

TEST(Runtime, InputExhausted) {
    expectError(
        "{ x : #; read(x); }",
        Stage::Runtime
    );
}

TEST(Runtime, InfiniteLoopLimit) {
    const auto result = run(
        "{ while true do write(1); }",
        "",
        100
    );

    EXPECT_EQ(result.stage, Stage::Runtime);
    EXPECT_EQ(result.steps, 100u);

    EXPECT_NE(
        result.error.find("limit"),
        std::string::npos
    );
}

// ==========================================
// Execution trace
// ==========================================

TEST(Trace, SnapshotCount) {
    const auto result = run(
        "{ x : #; x as 2 plus 3; write(x); }"
    );

    ASSERT_EQ(result.stage, Stage::Success);
    EXPECT_EQ(result.trace.size(), result.steps);
}

TEST(Trace, FinalStack) {
    const auto result = run("{ write(1); }");

    ASSERT_EQ(result.stage, Stage::Success);
    ASSERT_FALSE(result.trace.empty());

    EXPECT_EQ(result.trace.back().stack, "[]");
    EXPECT_EQ(result.trace.back().operation, "HALT");
}

TEST(Trace, FinalMemory) {
    const auto result = run(
        "{ x : #; x as 42; }"
    );

    ASSERT_EQ(result.stage, Stage::Success);
    ASSERT_FALSE(result.trace.empty());

    EXPECT_NE(
        result.trace.back().memory.find("x=42"),
        std::string::npos
    );
}

TEST(Trace, StepSequence) {
    const auto result = run(
        "{ i : #; for i as 1 to 3 do write(i); }"
    );

    ASSERT_EQ(result.stage, Stage::Success);

    for (std::size_t i = 0; i < result.trace.size(); ++i)
        EXPECT_EQ(result.trace[i].step, i + 1);
}

TEST(Trace, LoopBackJump) {
    const auto result = run(
        "{ i : #; for i as 1 to 3 do write(i); }"
    );

    ASSERT_EQ(result.stage, Stage::Success);

    bool backward = false;

    for (std::size_t i = 1; i < result.trace.size(); ++i) {
        if (result.trace[i].instruction <
            result.trace[i - 1].instruction) {
            backward = true;
        }
    }

    EXPECT_TRUE(backward);
}

TEST(Trace, PartialHistoryOnError) {
    const auto result = run(
        "{ write(1); write(1 div 0); }"
    );

    EXPECT_EQ(result.stage, Stage::Runtime);
    EXPECT_EQ(result.output, "1\n");

    ASSERT_FALSE(result.trace.empty());

    EXPECT_NE(
        result.trace.back().operation,
        "HALT"
    );
}