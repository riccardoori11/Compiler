// Doubles, recursion limits and AST printing, plus the todo.md language rules.
// Everything goes from source text to a value, like the REPL does.
#include "evaluator.hpp"
#include "parser.hpp"
#include "language_rules_tests.hpp"

#include <exception>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {

int checks = 0;
int failures = 0;

void check(bool passed, std::string_view name, std::string_view detail = {}) {
    ++checks;
    if (!passed) {
        ++failures;
        std::cerr << "FAIL: " << name << (detail.empty() ? "" : ": ") << detail << '\n';
    }
}

Value evaluate(std::string_view source) {
    Evaluator evaluator;
    Environment environment;
    Parser parser(lexxer{source});
    auto program = parser.ParseProgram();
    return evaluator.eval(*program, environment);
}

template <typename T>
void expect(std::string_view source, T expected) {
    try {
        const Value value = evaluate(source);
        const auto* actual = ricc::get_if<T>(&value);
        check(actual && *actual == expected, source, "wrong type or value");
    } catch (const std::exception& error) {
        check(false, source, error.what());
    }
}

void expect_error(std::string_view name, std::string_view message, std::string_view source) {
    try {
        evaluate(source);
        check(false, name, "expected an error");
    } catch (const std::runtime_error& error) {
        check(std::string_view{error.what()}.find(message) != std::string_view::npos,
              name, error.what());
    }
}

std::string repeat(std::string_view text, int count) {
    std::string result;
    for (int i = 0; i < count; ++i) result += text;
    return result;
}

void doubles() {
    expect("1.5;", 1.5);
    expect("123456789.0;", 123456789.0);   // a float would round this
    expect("double x = 3.1; x;", 3.1);
    expect("double x = 4; x;", 4.0);
    expect("double x = 1.0 / 3.0; x;", 1.0 / 3.0);
    expect("double x = 7 / 2; x;", 3.0);   // int division happens first
    expect("double half(double x) { return x / 2; } half(3);", 1.5);
    expect("double one() { return 1; } one();", 1.0);
    expect("double x = 2147483647; x + 1;", 2147483648.0);
    expect("-1.5;", -1.5);
    expect("- - 1.5;", 1.5);
    expect("2 - -1.5;", 3.5);
    expect("double x = 2.5; x > 2;", true);

    const std::string_view mismatch = "Wrong type mismatch";
    expect_error("double initializer for int", mismatch, "int x = 1.5;");
    expect_error("double initializer for bool", mismatch, "bool x = 1.5;");
    expect_error("bool initializer for double", mismatch, "double x = true;");
    expect_error("double argument for int", "Wrong Call parameter type", "int f(int x) { return x; } f(1.5);");
    expect_error("bool argument for double", "Wrong Call parameter type", "double f(double x) { return x; } f(true);");
    expect_error("double return from int", "Wrong return type", "int f() { return 1.5; } f();");
    expect_error("double division by zero", "divide by zero", "1.5 / 0.0;");
}

void depth_limits() {
    expect("int sum(int n) { if (n < 1) { return 0; } return n + sum(n - 1); } sum(1000);", 500500);
    expect_error("endless recursion", "recursion depth", "int f(int n) { return f(n); } f(1);");
    expect_error("mutual recursion", "recursion depth",
                 "int g(int n) { return n; } int f(int n) { if (true) { return 1 + f(n); } return g(n); } f(1);");

    expect(repeat("(", 500) + "1" + repeat(")", 500) + ";", 1);
    expect(repeat("1 + ", 2000) + "1;", 2001);
    for (const int count : {20000, 200000}) {
        expect_error("parentheses", "nested too deeply", repeat("(", count) + "1" + repeat(")", count) + ";");
        expect_error("prefix operators", "nested too deeply", repeat("!", count) + "true;");
        expect_error("blocks", "nested too deeply", repeat("if (true) {", count) + "1;" + repeat("}", count));
        expect_error("operator chain", "too long", repeat("1 + ", count) + "1;");
    }

    // The limit must reset, or every later evaluation would fail too.
    Evaluator evaluator;
    Environment environment;
    const auto run = [&](std::string_view source) {
        Parser parser(lexxer{source});
        auto program = parser.ParseProgram();
        return evaluator.eval(*program, environment);
    };
    run("int f(int n) { return f(n); }");
    for (int i = 0; i < 3; ++i) {
        try {
            run("f(1);");
            check(false, "repeated endless recursion", "expected an error");
        } catch (const std::runtime_error&) {
            const Value value = run("40 + 2;");
            check(ricc::get_if<int>(&value) && ricc::get<int>(value) == 42, "evaluator works after the limit");
        }
    }
}

language_rules_tests::Outcome interpret(std::string_view source) {
    using language_rules_tests::Error;
    try {
        const Value value = evaluate(source);
        if (const auto* integer = ricc::get_if<int>(&value)) return *integer;
        if (const auto* boolean = ricc::get_if<bool>(&value)) return *boolean;
        throw std::logic_error("result is neither int nor bool");
    } catch (const std::runtime_error& error) {
        const std::string_view message = error.what();
        const auto has = [&](std::string_view text) { return message.find(text) != std::string_view::npos; };
        if (has("divide by zero")) return Error::division_by_zero;
        if (has("overflow")) return Error::integer_overflow;
        if (has("no value associated")) return Error::uninitialized_read;
        if (has("already exsits")) return Error::duplicate_declaration;
        if (has("Wrong") || has("Invalid") || has("Condition")) return Error::type_mismatch;
        throw;
    }
}

} // namespace

int main() {
    doubles();
    depth_limits();
    std::cout << checks - failures << '/' << checks << " language feature checks passed\n";
    const int rules = language_rules_tests::run(interpret, std::cout);
    return failures == 0 && rules == 0 ? 0 : 1;
}
