// Every language feature, plus the original language rules.
// Everything goes from source text to a value, like the REPL does.
#include "evaluator.hpp"
#include "parser.hpp"
#include "language_rules_tests.hpp"

#include <exception>
#include <functional>
#include <iostream>
#include <sstream>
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
    Parser parser(Lexer{source});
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

    const std::string_view mismatch = "Type mismatch";
    expect_error("double initializer for int", mismatch, "int x = 1.5;");
    expect_error("double initializer for bool", mismatch, "bool x = 1.5;");
    expect_error("bool initializer for double", mismatch, "double x = true;");
    expect_error("double argument for int", "Type mismatch: parameter", "int f(int x) { return x; } f(1.5);");
    expect_error("bool argument for double", "Type mismatch: parameter", "double f(double x) { return x; } f(true);");
    expect_error("double return from int", "Type mismatch: the return type", "int f() { return 1.5; } f();");
    expect_error("double division by zero", "divide by zero", "1.5 / 0.0;");
}

void depth_limits() {
    expect("int sum(int n) { if (n < 1) { return 0; } return n + sum(n - 1); } sum(500);", 125250);
    expect_error("endless recursion", "recursion depth", "int f(int n) { return f(n); } f(1);");
    expect_error("mutual recursion", "recursion depth",
                 "int g(int n) { return n; } int f(int n) { if (true) { return 1 + f(n); } return g(n); } f(1);");

    expect(repeat("(", 500) + "1" + repeat(")", 500) + ";", 1);
    expect(repeat("1 + ", 1000) + "1;", 1001);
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
        Parser parser(Lexer{source});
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

// Runs a program and compares what it printed.
void expect_output(std::string_view source, std::string_view expected) {
    std::ostringstream output;
    try {
        Evaluator evaluator(output);
        Environment environment;
        Parser parser(Lexer{source});
        auto program = parser.ParseProgram();
        evaluator.eval(*program, environment);
        check(output.str() == expected, source, "printed: " + output.str());
    } catch (const std::exception& error) {
        check(false, source, error.what());
    }
}

void operators() {
    expect("7 % 3;", 1);
    expect("-7 % 3;", -1);
    expect("(-2147483647 - 1) % -1;", 0);
    expect("2 + 7 % 4 * 2;", 8);
    expect("1 != 2;", true);
    expect("2 <= 2;", true);
    expect("3 <= 2;", false);
    expect("2 >= 3;", false);
    expect("2.5 >= 2;", true);
    expect("true != false;", true);
    expect("1 < 2 && 2 < 3;", true);
    expect("false || 1 == 1;", true);
    expect("true || false && false;", true);   // && binds tighter
    expect("false && 1 / 0 == 1;", false);      // the right side is skipped
    expect("true || 1 / 0 == 1;", true);
    expect_error("remainder by zero", "divide by zero", "1 % 0;");
    expect_error("remainder of doubles", "needs two ints", "1.5 % 2;");
    expect_error("and needs bools", "needs a bool", "1 && true;");
    expect_error("or checks the right side", "needs a bool", "false || 1;");
    expect_error("single ampersand", "Unexpected character '&'", "true & false;");
}

void strings() {
    expect("\"ab\" + \"cd\";", ricc::String("abcd"));
    expect("string s = \"a\"; s = s + \"b\"; s;", ricc::String("ab"));
    expect("\"a\\n\\t\\\"\\\\\";", ricc::String("a\n\t\"\\"));
    expect("\"a\" == \"a\";", true);
    expect("\"a\" != \"a\";", false);
    expect("\"// not a comment }\";", ricc::String("// not a comment }"));
    expect_error("string plus int", "string and int", "\"a\" + 1;");
    expect_error("string order", "Invalid operator for strings", "\"a\" < \"b\";");
    expect_error("string for int", "'x' is int, but the value is string", "int x = \"a\";");
    expect_error("unterminated", "Unterminated string", "string s = \"abc;");
    expect_error("unterminated at a newline", "Unterminated string", "\"abc\n\";");
    expect_error("unknown escape", "Unknown escape", "\"\\q\";");
    check(Inspect(Value{ricc::String("a\"\n")}) == "\"a\\\"\\n\"", "strings are shown quoted");
}

void assignment_and_loops() {
    expect("int x = 1; x = x + 1; x;", 2);
    expect("int x; x = 5; x;", 5);
    expect("double x = 1; x = 2; x;", 2.0);
    expect("int x = 1; if (true) { x = 2; } x;", 2);
    expect("int x = 1; if (true) { int x = 5; x = 6; } x;", 1);
    expect("int x = 1; int set() { x = 9; return 0; } set(); x;", 9);
    expect("int i = 0; int sum = 0; while (i < 10) { i = i + 1; sum = sum + i; } sum;", 55);
    expect("int i = 0; while (i < 3) { int local = i; i = local + 1; } i;", 3);
    expect("int f() { while (true) { return 7; } return 0; } f();", 7);
    expect("int i = 0; while (i < 100000) { i = i + 1; } i;", 100000);
    expect("int x = 3; if (x == 1) { 10; } else if (x == 3) { 30; } else { 0; }", 30);
    expect("int x = 9; if (x == 1) { 10; } else if (x == 3) { 30; } else { 0; }", 0);
    expect_error("assign to nothing", "could not find name 'x'", "x = 1;");
    expect_error("assign another type", "'x' is int, but the value is bool", "int x = 1; x = true;");
    expect_error("assign to a function", "is function", "int f() { return 1; } f = 2;");
    expect_error("while needs a bool", "Condition must be a bool", "while (1) {}");
    expect_error("long else if chain", "nested too deeply", "if (false) {}" + repeat(" else if (false) {}", 20000));
}

void functions_and_print() {
    expect_output("print(1, 2.5, true, \"hi\");", "1 2.5 true hi\n");
    expect_output("print();", "\n");
    expect_output("void hi(string name) { print(\"hi\", name); } hi(\"you\");", "hi you\n");
    expect_output("int print(int x) { return x; } print(3);", "");   // can be replaced
    expect_output("// nothing here\nprint(1); // or here", "1\n");
    expect_error("void variable", "Only functions can be void", "void x = 1;");
    expect_error("void returns a value", "void function can't return", "void f() { return 1; } f();");
    expect_error("argument count", "expected 1, got 2", "int f(int x) { return x; } f(1, 2);");
}

void positions() {
    struct Case { std::string_view source; int line; int column; };
    const Case cases[] = {
        {"int x = 1.5;", 1, 9},                          // the value with the wrong type
        {"int x = 1;\n  y;", 2, 3},                      // an unknown name
        {"int f(int n) {\n    return n / 0;\n}\nf(1);", 2, 14},   // the innermost failure
        {"int f(int n) { return n; }\nf(true);", 2, 3},  // the argument, not the call
        {"int x = 1\nint y = 2;", 1, 10},                // where the ';' is missing
        {"\"a\"\n1;", 1, 4},
        {"print(1;\n", 1, 8},
        {"// comment\n\n\t@;", 3, 2},
        {"if (true) {\n1;", 2, 3},
        {"int x = 1;\nint x = 2;", 2, 5},
    };
    for (const auto& test : cases) {
        try {
            evaluate(test.source);
            check(false, test.source, "expected an error");
        } catch (const LanguageError& error) {
            check(error.line == test.line && error.column == test.column, test.source,
                  std::to_string(error.line) + ":" + std::to_string(error.column) + " " + error.what());
        } catch (const std::exception& error) {
            check(false, test.source, "error has no position");
        }
    }
    check(formatError(LanguageError("Oops", 2, 3), "a;\n\t b;\n", "f.ricc")
              == "error: Oops\n  --> f.ricc:2:3\n   |\n 2 | \t b;\n   | \t ^\n",
          "errors show the line and a caret");
    check(formatError(LanguageError("Oops", 9, 1), "a;", "f") == "error: Oops\n  --> f:9:1\n",
          "a line outside the source is not shown");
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
        if (has("already exists")) return Error::duplicate_declaration;
        if (has("mismatch") || has("Invalid") || has("Condition")) return Error::type_mismatch;
        throw;
    }
}

} // namespace

int main() {
    doubles();
    depth_limits();
    operators();
    strings();
    assignment_and_loops();
    functions_and_print();
    positions();
    std::cout << checks - failures << '/' << checks << " language feature checks passed\n";
    const int rules = language_rules_tests::run(interpret, std::cout);
    return failures == 0 && rules == 0 ? 0 : 1;
}
