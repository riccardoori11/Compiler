#pragma once

#include "ast.hpp"
#include "token.hpp"
#include <memory>
#include "shared_ptr.hpp"
#include <optional>
#include "unordered_map.hpp"
#include <variant>
#include <format>
#include <string>
#include <string_view>
#include <iostream>
#include <vector>
#include "vector.hpp"
#include "variant.hpp"
#include "optional.hpp"

/*
 * std::monostate represents a Null state
 * */


struct EnvironmentFrame;

struct Parameter{
		ricc::String name;
		TokenType parameter_type;
};

struct FunctionObj{
		ricc::Vector<Parameter> parameters;
		TokenType function_type{TokenType::ILLEGAL};
		ricc::shared_ptr<BlockStatements> block;
		ricc::weak_ptr<EnvironmentFrame> env;

};

using Value = ricc::variant<std::monostate,int,float,double,bool,ricc::shared_ptr<FunctionObj>,ricc::String>;
struct ExecutionResult{

		Value value{std::monostate{}};
		bool is_return{false};

};

struct Binding{

		TokenType type;
		ricc::optional<Value> value;

};



// The value as the REPL shows it, with strings in quotes.
std::string Inspect(const Value& value);

// The value as print() writes it.
std::string display(const Value& value);

// Name of a declared type, for messages.
std::string_view typeName(TokenType type);

std::string_view type(const Value& value);


