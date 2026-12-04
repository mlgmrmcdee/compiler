#include "interpreter.hpp"

#include <charconv>
#include <cmath>
#include <iomanip>
#include <istream>
#include <limits>
#include <locale>
#include <ostream>
#include <sstream>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace mc {

std::string formatValue(const Value& value) {
    std::ostringstream out;
    out.imbue(std::locale::classic());

    std::visit([&](auto v) {
        using T = decltype(v);

        if constexpr (std::is_same_v<T, bool>) {
            out << (v ? "true" : "false");
        } else if constexpr (std::is_same_v<T, double>) {
            out << std::setprecision(15) << v;
        } else {
            out << v;
        }
    }, value);

    return out.str();
}

namespace {

using Int = std::int64_t;

constexpr Int MIN = std::numeric_limits<Int>::min();
constexpr Int MAX = std::numeric_limits<Int>::max();

struct Address {
    std::size_t index;
};

struct Label {
    std::size_t index;
};

using StackItem = std::variant<Value, Address, Label>;

[[noreturn]] void fail(const std::string& message) {
    throw std::runtime_error(message);
}

bool isNumeric(const Value& value) {
    return !std::holds_alternative<bool>(value);
}

bool isReal(const Value& value) {
    return std::holds_alternative<double>(value);
}

double realValue(const Value& value) {
    if (auto v = std::get_if<double>(&value))
        return *v;

    if (auto v = std::get_if<Int>(&value))
        return static_cast<double>(*v);

    fail("Expected numeric value");
}

bool boolValue(const Value& value) {
    if (auto v = std::get_if<bool>(&value))
        return *v;

    fail("Expected Boolean value");
}

Int checkedAdd(Int a, Int b) {
    if ((b > 0 && a > MAX - b) ||
        (b < 0 && a < MIN - b))
        fail("Integer overflow in addition");

    return a + b;
}

Int checkedSubtract(Int a, Int b) {
    if ((b > 0 && a < MIN + b) ||
        (b < 0 && a > MAX + b))
        fail("Integer overflow in subtraction");

    return a - b;
}

Int checkedMultiply(Int a, Int b) {
    if (a == 0 || b == 0)
        return 0;

    bool overflow = false;

    if (a > 0) {
        if (b > 0)
            overflow = a > MAX / b;
        else
            overflow = b < MIN / a;
    } else {
        if (b > 0)
            overflow = a < MIN / b;
        else
            overflow = a < MAX / b;
    }

    if (overflow)
        fail("Integer overflow in multiplication");

    return a * b;
}

Int checkedDivide(Int a, Int b) {
    if (b == 0)
        fail("Division by zero");

    if (a == MIN && b == -1)
        fail("Integer overflow in division");

    return a / b;
}

Value arithmetic(OpCode op, const Value& a, const Value& b) {
    if (!isNumeric(a) || !isNumeric(b))
        fail("Arithmetic requires numeric operands");

    if (isReal(a) || isReal(b)) {
        double x = realValue(a);
        double y = realValue(b);
        double result = 0;

        switch (op) {
        case OpCode::Add:
            result = x + y;
            break;

        case OpCode::Subtract:
            result = x - y;
            break;

        case OpCode::Multiply:
            result = x * y;
            break;

        case OpCode::Divide:
            if (y == 0.0)
                fail("Division by zero");

            result = x / y;
            break;

        default:
            fail("Invalid arithmetic operation");
        }

        if (!std::isfinite(result))
            fail("Real arithmetic overflow");

        return result;
    }

    Int x = std::get<Int>(a);
    Int y = std::get<Int>(b);

    switch (op) {
    case OpCode::Add:
        return checkedAdd(x, y);

    case OpCode::Subtract:
        return checkedSubtract(x, y);

    case OpCode::Multiply:
        return checkedMultiply(x, y);

    case OpCode::Divide:
        return checkedDivide(x, y);

    default:
        fail("Invalid arithmetic operation");
    }
}

// Compare an integer with a real without rounding
// the integer to double first.
int compareIntReal(Int a, double b) {
    if (!std::isfinite(b))
        fail("Invalid real operand");

    constexpr double limit = 9223372036854775808.0;

    if (b >= limit)
        return -1;

    if (b < -limit)
        return 1;

    Int truncated = static_cast<Int>(b);

    if (a < truncated) return -1;
    if (a > truncated) return 1;

    double whole = std::trunc(b);

    if (b > whole) return -1;
    if (b < whole) return 1;

    return 0;
}

int compareNumeric(const Value& a, const Value& b) {
    if (!isReal(a) && !isReal(b)) {
        Int x = std::get<Int>(a);
        Int y = std::get<Int>(b);

        return x < y ? -1 : x > y ? 1 : 0;
    }

    if (!isReal(a))
        return compareIntReal(
            std::get<Int>(a), std::get<double>(b)
        );

    if (!isReal(b))
        return -compareIntReal(
            std::get<Int>(b), std::get<double>(a)
        );

    double x = std::get<double>(a);
    double y = std::get<double>(b);

    return x < y ? -1 : x > y ? 1 : 0;
}

Value comparison(OpCode op, const Value& a, const Value& b) {
    if (!isNumeric(a) || !isNumeric(b)) {
        if (!std::holds_alternative<bool>(a) ||
            !std::holds_alternative<bool>(b))
            fail("Incompatible comparison operands");

        bool x = boolValue(a);
        bool y = boolValue(b);

        if (op == OpCode::Equal)
            return x == y;

        if (op == OpCode::NotEqual)
            return x != y;

        fail("Boolean ordering is prohibited");
    }

    int cmp = compareNumeric(a, b);

    switch (op) {
    case OpCode::Equal: return cmp == 0;
    case OpCode::NotEqual: return cmp != 0;
    case OpCode::Less: return cmp < 0;
    case OpCode::LessEqual: return cmp <= 0;
    case OpCode::Greater: return cmp > 0;
    case OpCode::GreaterEqual: return cmp >= 0;
    default: fail("Invalid comparison operation");
    }
}

Value convert(Value value, ValueType type) {
    switch (type) {
    case ValueType::Integer:
        if (std::holds_alternative<Int>(value))
            return value;
        break;

    case ValueType::Real:
        if (isNumeric(value))
            return realValue(value);
        break;

    case ValueType::Boolean:
        if (std::holds_alternative<bool>(value))
            return value;
        break;
    }

    fail("Incompatible runtime assignment");
}

Value readValue(std::istream& input, ValueType type) {
    std::string text;

    if (!(input >> text))
        fail("Input exhausted");

    if (type == ValueType::Boolean) {
        if (text == "true" || text == "1")
            return true;

        if (text == "false" || text == "0")
            return false;

        fail("Expected Boolean input");
    }

    // Runtime input accepts signed decimal numbers.
    std::string_view view = text;

    if (!view.empty() && view.front() == '+')
        view.remove_prefix(1);

    if (view.empty() || view.front() == '+')
        fail("Invalid numeric input");

    if (text.front() == '+' && view.front() == '-')
        fail("Invalid numeric input");

    if (type == ValueType::Integer) {
        Int value = 0;

        auto r = std::from_chars(
            view.data(),
            view.data() + view.size(),
            value
        );

        if (r.ec != std::errc{} ||
            r.ptr != view.data() + view.size())
            fail("Expected Integer input");

        return value;
    }

    double value = 0;

    auto r = std::from_chars(
        view.data(),
        view.data() + view.size(),
        value,
        std::chars_format::general
    );

    if (r.ec != std::errc{} ||
        r.ptr != view.data() + view.size() ||
        !std::isfinite(value))
        fail("Expected finite Real input");

    return value;
}

class Machine {
public:
    Machine(
        const SemanticResult& compiled,
        std::istream& input,
        std::ostream& output,
        std::size_t maxSteps,
        TraceCallback trace
    )
        : compiled_(compiled),
          program_(compiled.poliz),
          input_(input),
          output_(output),
          maxSteps_(maxSteps),
          trace_(std::move(trace)) {}

    RuntimeResult run() {
        try {
            initialize();

            while (true) {
                if (pc_ >= program_.code.size())
                    fail("Instruction pointer out of range");

                if (result_.steps >= maxSteps_)
                    fail("Execution step limit exceeded");

                ++result_.steps;

                const auto address = pc_;
                const auto& instruction = program_.code[pc_];

                if (instruction.op == OpCode::Halt) {
                    if (!stack_.empty())
                        fail("Stack is not empty at HALT");

                    recordTrace(address, instruction);
                    break;
                }

                executeInstruction(instruction);
                recordTrace(address, instruction);
            }
        } catch (const std::exception& e) {
            result_.error = RuntimeError{pc_, e.what()};
        }

        return std::move(result_);
    }

private:
    const SemanticResult& compiled_;
    const PolizProgram& program_;
    std::istream& input_;
    std::ostream& output_;
    std::size_t maxSteps_;
    TraceCallback trace_;

    RuntimeResult result_;
    std::vector<ValueType> types_;
    std::vector<StackItem> stack_;
    std::size_t pc_ = 0;

    void recordTrace(
        std::size_t address,
        const Instruction& instruction
    ) {
        if (!trace_)
            return;

        std::ostringstream stack;
        std::ostringstream memory;
        std::ostringstream output;

        stack << "[";

        for (std::size_t i = 0; i < stack_.size(); ++i) {
            if (i)
                stack << ", ";

            std::visit([&](const auto& item) {
                using T = std::decay_t<decltype(item)>;

                if constexpr (std::is_same_v<T, Value>) {
                    stack << formatValue(item);
                } else if constexpr (
                    std::is_same_v<T, Address>
                ) {
                    stack << "&"
                          << program_.variables.at(item.index);
                } else {
                    stack << "L" << item.index;
                }
            }, stack_[i]);
        }

        stack << "]";

        for (std::size_t i = 0;
             i < result_.memory.size(); ++i) {
            if (i)
                memory << "; ";

            memory << program_.variables[i] << "=";

            if (result_.memory[i])
                memory << formatValue(*result_.memory[i]);
            else
                memory << "?";
        }

        if (!result_.output.empty())
            output << formatValue(result_.output.back());

        trace_(TraceStep{
            result_.steps,
            address,
            formatInstruction(program_, instruction),
            stack.str(),
            memory.str(),
            output.str()
        });
    }

    void initialize() {
        if (!compiled_.ok())
            fail("Cannot execute an invalid program");

        if (program_.code.empty())
            fail("POLIZ is empty");

        result_.memory.resize(program_.variables.size());

        for (const auto& name : program_.variables) {
            bool found = false;

            for (const auto& symbol : compiled_.symbols) {
                if (symbol.name == name) {
                    types_.push_back(symbol.type);
                    found = true;
                    break;
                }
            }

            if (!found) {
                if (!name.starts_with("$limit"))
                    fail("Unknown POLIZ variable: " + name);

                types_.push_back(ValueType::Integer);
            }
        }
    }

    void checkAddress(std::size_t address) const {
        if (address >= result_.memory.size())
            fail("Invalid variable address");
    }

    void checkLabel(std::size_t label) const {
        if (label >= program_.code.size())
            fail("Invalid jump target");
    }

    template<class T>
    T pop() {
        if (stack_.empty())
            fail("Stack underflow");

        auto item = std::move(stack_.back());
        stack_.pop_back();

        if (!std::holds_alternative<T>(item))
            fail("Invalid stack item type");

        return std::get<T>(item);
    }

    void push(Value value) {
        stack_.emplace_back(value);
    }

    void store(std::size_t address, Value value) {
        checkAddress(address);

        result_.memory[address] =
            convert(value, types_[address]);
    }

    void executeInstruction(const Instruction& instruction) {
        switch (instruction.op) {
        case OpCode::PushConstant:
            push(instruction.value);
            break;

        case OpCode::PushAddress:
            checkAddress(instruction.operand);
            stack_.emplace_back(Address{instruction.operand});
            break;

        case OpCode::Load: {
            auto address = instruction.operand;

            checkAddress(address);

            if (!result_.memory[address].has_value())
                fail("Uninitialized runtime variable: " +
                     program_.variables[address]);

            push(*result_.memory[address]);
            break;
        }

        case OpCode::Store: {
            auto value = pop<Value>();
            auto address = pop<Address>();

            store(address.index, value);
            break;
        }

        case OpCode::Add:
        case OpCode::Subtract:
        case OpCode::Multiply:
        case OpCode::Divide: {
            auto right = pop<Value>();
            auto left = pop<Value>();

            push(arithmetic(instruction.op, left, right));
            break;
        }

        case OpCode::And:
        case OpCode::Or: {
            bool right = boolValue(pop<Value>());
            bool left = boolValue(pop<Value>());

            push(instruction.op == OpCode::And
                ? left && right
                : left || right);

            break;
        }

        case OpCode::Not:
            push(!boolValue(pop<Value>()));
            break;

        case OpCode::Equal:
        case OpCode::NotEqual:
        case OpCode::Less:
        case OpCode::LessEqual:
        case OpCode::Greater:
        case OpCode::GreaterEqual: {
            auto right = pop<Value>();
            auto left = pop<Value>();

            push(comparison(instruction.op, left, right));
            break;
        }

        case OpCode::Read: {
            auto address = pop<Address>();

            checkAddress(address.index);

            auto value = readValue(
                input_, types_[address.index]
            );

            store(address.index, value);
            break;
        }

        case OpCode::Write: {
            auto value = pop<Value>();

            output_ << formatValue(value) << '\n';

            if (!output_)
                fail("Output stream failure");

            result_.output.push_back(value);
            break;
        }

        case OpCode::PushLabel:
            checkLabel(instruction.operand);
            stack_.emplace_back(Label{instruction.operand});
            break;

        case OpCode::Jump: {
            auto label = pop<Label>();

            checkLabel(label.index);

            pc_ = label.index;
            return;
        }

        case OpCode::JumpFalse: {
            auto label = pop<Label>();
            bool condition = boolValue(pop<Value>());

            checkLabel(label.index);

            if (!condition) {
                pc_ = label.index;
                return;
            }

            break;
        }

        case OpCode::Halt:
            fail("Unexpected HALT");

        default:
            fail("Unknown instruction");
        }

        ++pc_;
    }
};

}

RuntimeResult Interpreter::execute(
    const SemanticResult& compiled,
    std::istream& input,
    std::ostream& output,
    std::size_t maxSteps,
    TraceCallback trace
) const {
    return Machine(
        compiled, input, output, maxSteps,
        std::move(trace)
    ).run();
}

}