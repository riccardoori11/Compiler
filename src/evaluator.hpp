#pragma once
#include "ast.hpp"
#include "depth_guard.hpp"
#include "diagnostics.hpp"
#include "object.hpp"
#include "token.hpp"
#include "environment.hpp"
#include <iostream>
#include <limits>
#include <memory>
#include "unique_ptr.hpp"
#include "vector.hpp"
#include <stdexcept>
#include <type_traits>
#include <typeinfo>
#include "unordered_map.hpp"
#include "unordered_set.hpp"
#include <variant>
#include <vector>

using VectorStatement = ricc::Vector<ricc::unique_ptr<Statement>>;
template<typename T>
constexpr bool is_numeric = std::is_arithmetic_v<T> && !std::is_same_v<T, bool>;

template<typename T>
constexpr bool is_BOOL = std::is_same_v<T, bool>;

// The node as a T, or nullptr if it's another kind. Every node class is a leaf,
// so comparing the exact type is enough, and much faster than dynamic_cast.
template<typename T>
const T* as(const Node& node){
		return typeid(node) == typeid(T) ? static_cast<const T*>(&node) : nullptr;
}

class Evaluator{

private:

		ricc::unordered_set<ricc::shared_ptr<EnvironmentFrame>> captured_environments;

		// Nested eval()/execute() calls allowed before reporting an error. Chosen so
		// the worst case fits the usual 8 MB stack; builds without optimization
		// or with AddressSanitizer use far more stack per call.
#if defined(__SANITIZE_ADDRESS__)
		static constexpr std::size_t MAX_DEPTH{2500};
#elif !defined(__OPTIMIZE__)
		static constexpr std::size_t MAX_DEPTH{5000};
#else
		static constexpr std::size_t MAX_DEPTH{6000};
#endif
		static constexpr const char* DEPTH_ERROR{"Maximum recursion depth exceeded"};
		std::size_t depth{};

		// where print() writes
		std::ostream* output{&std::cout};

		// Where a double is declared, an int or float is widened to double.
		// Nothing else converts: int x = 1.5; is still a type mismatch.
		static Value convertTo(TokenType type, Value value){

				if (type == TokenType::DOUBLE){
						if (const auto* integer = ricc::get_if<int>(&value)){
								return Value{static_cast<double>(*integer)};
						}
						if (const auto* floating = ricc::get_if<float>(&value)){
								return Value{static_cast<double>(*floating)};
						}
				}
				return value;
		}

// Runs one step. An error that has no position yet gets this node's, so the
// innermost node that failed is the one reported.
template <typename Step>
auto withLocation(const Node& node, Step step){

		DepthGuard guard(depth, MAX_DEPTH, DEPTH_ERROR);
		try{
				return step();
		}
		catch (const LanguageError&){
				throw;
		}
		catch (const std::runtime_error& error){
				const Token* token = node.where();
				if (!token || token->line == 0){
						throw;
				}
				throw LanguageError(error.what(), *token);
		}
}

[[noreturn]] static void typeMismatch(std::string_view what, TokenType expected, const Value& actual, const Node* at){

		std::string message = "Type mismatch: ";
		message += what;
		message += " is ";
		message += typeName(expected);
		message += ", but the value is ";
		message += type(actual);
		const Token* token = at ? at->where() : nullptr;
		if (token){
				throw LanguageError(message, *token);
		}
		throw std::runtime_error(message);
}

static std::string quoted(const ricc::String& name){
		return std::string("'") + name.c_str() + "'";
}

    static void validateIntegerInfix(TokenType op, int a, int b){
        constexpr int minimum = std::numeric_limits<int>::min();
        constexpr int maximum = std::numeric_limits<int>::max();
        bool overflow = false;

        switch (op){
            case TokenType::PLUS:
                overflow = (b > 0 && a > maximum - b)
                    || (b < 0 && a < minimum - b);
                break;
            case TokenType::MINUS:
                overflow = (b > 0 && a < minimum + b)
                    || (b < 0 && a > maximum + b);
                break;
            case TokenType::MULTIPLICATION:
                overflow = (a > 0 && b > 0 && a > maximum / b)
                    || (a > 0 && b < 0 && b < minimum / a)
                    || (a < 0 && b > 0 && a < minimum / b)
                    || (a < 0 && b < 0 && a < maximum / b);
                break;
            case TokenType::DIVISION:
                overflow = a == minimum && b == -1;
                break;
            default:
                return;
        }

        if (overflow){
            throw std::runtime_error("Integer overflow");
        }
    }


public:

Evaluator() = default;

explicit Evaluator(std::ostream& output):output(&output){}


bool MatchesType(TokenType type, const Value& val){

		static const ricc::unordered_map<TokenType, std::size_t> map{
				{TokenType::INT, Value{int{}}.index()},
				{TokenType::DOUBLE, Value{double{}}.index()},
				{TokenType::BOOL, Value{bool{}}.index()},
				{TokenType::FLOAT, Value{float{}}.index()},
				{TokenType::STRING, Value{ricc::String{}}.index()}
		};

		const auto it = map.find(type);
		return it != map.end() && val.index() == it->second;
}

ExecutionResult evalStatement(const VectorStatement& statements, Environment& env){

		if (statements.empty()){

				throw std::runtime_error("Empty statements");
		}

		ExecutionResult result{};

		for (const auto& statement: statements){

				if (!statement){
						throw std::runtime_error("Invalid null statement");
				}
				result = execute(*statement,env);

				if (result.is_return){

						return result;
				}
		}

		return result;
}

ExecutionResult execute(const Statement& node, Environment& env){

		return withLocation(node, [&]{ return executeNode(node, env); });
}

private:

ExecutionResult declareFunction(const FunctionLiteral& node, Environment& env){

		if (!node.name || !node.FunctionBody){
				throw std::runtime_error("Invalid function declaration");
		}
		FunctionObj func{};
		func.function_type = node.type; 
		captured_environments.insert(env.frame);
		func.env = env.frame;

		for (const auto& param: node.Parameters){
				if (!param || !param->name){
						throw std::runtime_error("Invalid function parameter");
				}
				func.parameters.push_back(Parameter(
										param->name->value,
										param->binding_type.tokentype
										));
		}

		func.block = node.FunctionBody;

		Binding binding{
				TokenType::FUNCTION,
				Value(ricc::make_shared<FunctionObj>(std::move(func)))
		};

		env.define(node.name->value, binding);
		return ExecutionResult{};
}

ExecutionResult declareVariable(const VariableDeclaration& node, Environment& env){

		if (!node.name){
				throw std::runtime_error("Invalid variable declaration");
		}
		Binding var{};
		var.type = node.token.tokentype;
		if (node.value){

				var.value = convertTo(var.type, eval(*node.value,env));
		}
		if (var.value && !MatchesType(var.type, *var.value )){
				typeMismatch(quoted(node.name->value), var.type, *var.value, node.value.get());
		}

		env.define(node.name->value, var);
		return ExecutionResult{};
}

ExecutionResult assign(const AssignmentStatement& node, Environment& env){

		Value value = eval(*node.value,env);
		const auto* binding = env.Find(node.name->value);
		if (!binding){
				throw std::runtime_error("could not find name " + quoted(node.name->value));
		}
		const TokenType declared = binding->type;
		value = convertTo(declared, std::move(value));
		if (!MatchesType(declared, value)){
				typeMismatch(quoted(node.name->value), declared, value, node.value.get());
		}
		env.Set(node.name->value, Binding{declared, std::move(value)});
		return ExecutionResult{};
}

ExecutionResult loop(const WhileStatement& node, Environment& env){

		while (isTruthy(eval(*node.condition,env))){
				ExecutionResult result = execute(*node.body,env);
				if (result.is_return){
						return result;
				}
		}
		return ExecutionResult{};
}

ExecutionResult executeNode(const Statement& node, Environment& env){

		if (const auto *ptr = as<Return>(node)){

				if (!ptr->Returnvalue){

						throw std::runtime_error("Return must have value associated with it");
				}
				return ExecutionResult(eval(*ptr->Returnvalue,env),true);
		}
		else if(const auto *ptr = as<ExpressionStatement>(node)){
				if (!ptr->expr){
						throw std::runtime_error("Invalid expression statement");
				}
				return ExecutionResult(eval(*ptr->expr,env),false);
		}
		else if(const auto *ptr = as<FunctionLiteral>(node)){
				return declareFunction(*ptr,env);
		}
		else if(const auto *ptr = as<VariableDeclaration>(node)){
				return declareVariable(*ptr,env);
		}

		else if(const auto *ptr = as<Program>(node)){

				return evalStatement(ptr->statements,env);
		}

		else if(const auto *ptr = as<BlockStatements>(node)){
				if (ptr->Block_Statements.empty()){
						return ExecutionResult{};
				}
				Environment block_env(&env);
				return evalStatement(ptr->Block_Statements,block_env);
		}
		else if(const auto *ptr = as<IfStatement>(node)){
				return evalIf(*ptr, env);
		}
		else if(const auto *ptr = as<AssignmentStatement>(node)){
				return assign(*ptr,env);
		}
		else if(const auto *ptr = as<WhileStatement>(node)){
				return loop(*ptr,env);
		}

		else{
				throw std::runtime_error("Unrecognised AST");
		}

}

public:




Value evalInfixExpression(const Token& op, const Value& left, const Value& right){

		return ricc::visit([&](const auto& a, const auto& b) -> Value{

				using A = std::remove_cvref_t<decltype(a)>; 
				using B = std::remove_cvref_t<decltype(b)>;

				if constexpr (is_numeric<A> && is_numeric<B>) {
						if constexpr (std::is_same_v<A, int> && std::is_same_v<B, int>){
								validateIntegerInfix(op.tokentype, a, b);
						}

						switch (op.tokentype){

								case TokenType::PLUS:
										return Value(a+b);
								case TokenType::MINUS:
										return Value(a-b);
								case TokenType::MULTIPLICATION:
										return Value(a*b);
								case TokenType::DIVISION:
										if (b == 0){
												throw std::runtime_error("Can't divide by zero");
										}
										return Value(a / b);
								case TokenType::COMPARE:
										return Value(a == b);

								case TokenType::LESS:
										return Value(a < b);

								case TokenType::GREATER:
										return Value(a > b);

								case TokenType::NOT_EQUAL:
										return Value(a != b);

								case TokenType::LESS_EQUAL:
										return Value(a <= b);

								case TokenType::GREATER_EQUAL:
										return Value(a >= b);

								case TokenType::MODULO:
										if constexpr (std::is_same_v<A, int> && std::is_same_v<B, int>){
												if (b == 0){
														throw std::runtime_error("Can't divide by zero");
												}
												// INT_MIN % -1 overflows in C++, though the answer is 0
												return Value(b == -1 ? 0 : a % b);
										}
										else{
												throw std::runtime_error("Invalid operands: '%' needs two ints");
										}
								default:
										throw std::runtime_error("unknown token type");
						}
				}
				else if constexpr (is_BOOL<A> && is_BOOL<B>) {
						if (op.tokentype == TokenType::COMPARE){
								return Value(a == b);
						}
						else if (op.tokentype == TokenType::NOT_EQUAL){
								return Value(a != b);
						}
						else{
								throw std::runtime_error("Invalid operator for bools: use ==, !=, && or ||");
						}
				}
				else if constexpr (std::is_same_v<A, ricc::String> && std::is_same_v<B, ricc::String>) {
						switch (op.tokentype){
								case TokenType::PLUS:
										return Value(a + b);
								case TokenType::COMPARE:
										return Value(a == b);
								case TokenType::NOT_EQUAL:
										return Value(!(a == b));
								default:
										throw std::runtime_error("Invalid operator for strings: use +, == or !=");
						}
				}
				else{
						std::string message = "Invalid operands for '";
						message += op.text.c_str();
						message += "': ";
						message += type(left);
						message += " and ";
						message += type(right);
						throw std::runtime_error(message);
				}

						},left,right);
		
}

Value evalPrefixExpression(const Token& op, const Value& right){

		switch (op.tokentype){

				case TokenType::MINUS:
				 {
						if (const auto* value = ricc::get_if<double>(&right)){
								return Value{-*value};
						}
						if (const auto* value = ricc::get_if<float>(&right)){
								return Value{-*value};
						}
						if (!ricc::holds_alternative<int>(right)){

								throw std::runtime_error("Invalid operand for '-': needs a number");
						}

						int val = ricc::get<int>(right);
						if (val == std::numeric_limits<int>::min()){
								throw std::runtime_error("Integer overflow");
						}

						return Value{-val};
				 }

				case TokenType::NOT:
				 {if (!ricc::holds_alternative<bool>(right)){
								throw std::runtime_error("Invalid operand for '!': needs a bool");
						}
						
						bool val = ricc::get<bool>(right);

						return Value(!val);

				 }
				default:
						throw std::runtime_error("Unknown unary expression");
		}

}

bool isTruthy(const Value& value){

		if (!ricc::holds_alternative<bool>(value)){
				throw std::runtime_error("Condition must be a bool");
		}

		return ricc::get<bool>(value);

}


ExecutionResult evalIf(const IfStatement& node, Environment& env){

		if (!node.condition || !node.Consequence){
				throw std::runtime_error("Invalid if statement");
		}
		const auto& condition = eval(*node.condition,env);

		const auto& consequence = isTruthy(condition);

		if (consequence){

				return execute(*node.Consequence, env);
		}
		else if (node.Alternative){

				return execute(*node.Alternative,env);
		}

		else{
				return ExecutionResult{};
		}
}

// Arguments are evaluated in the caller's scope and defined in the call's scope.
void bindArguments(const FunctionObj& function, const ricc::Vector<ricc::unique_ptr<Expression>>& arguments,
				Environment& call_env, Environment& env){

		for (std::size_t i{}; i < function.parameters.size(); ++i){

				const auto& arg = function.parameters[i];

				if (!arguments.at(i)){
						throw std::runtime_error("Invalid call argument");
				}
				Value val = convertTo(arg.parameter_type, eval(*arguments.at(i), env));

				if (!MatchesType(arg.parameter_type,val)){
						typeMismatch("parameter " + quoted(arg.name), arg.parameter_type, val, arguments.at(i).get());
				}

				call_env.define(arg.name,
								Binding{arg.parameter_type,val}
								);
		}
}

public:

Value evalCallExpression(const CallExpression* node, Environment& env){

		if (!node || !node->function_name || !node->arguments){
				throw std::runtime_error("Invalid call expression");
		}
		// print is built in, unless the program declares its own
		if (const auto* name = as<Identifier>(*node->function_name);
						name && name->value == "print" && !env.Find(name->value)){
				return print(*node->arguments, env);
		}
		Value callee = eval(*node->function_name,env);

		const auto* callable = ricc::get_if<ricc::shared_ptr<FunctionObj>>(&callee);
		if (!callable){
				throw std::runtime_error("Value is not callable");
		}
		auto function = *callable;

		if (!function){

				throw std::runtime_error("null function");
		}
		if (!function->block){
				throw std::runtime_error("Function has no body");
		}

		if ((node->arguments->size() != function->parameters.size())){

				throw std::runtime_error("Wrong number of arguments: expected " + std::to_string(function->parameters.size())
								+ ", got " + std::to_string(node->arguments->size()));
		}

		auto defining_env = function->env.lock();
		if (!defining_env){
				throw std::runtime_error("Function environment has expired");
		}
		Environment call_env(std::move(defining_env));

		bindArguments(*function, *node->arguments, call_env, env);

		ExecutionResult res{};
		if (!function->block->Block_Statements.empty()){
				res = evalStatement(function->block->Block_Statements,call_env);
		}

		if (function->function_type == TokenType::VOID){
				if (res.is_return){
						throw std::runtime_error("A void function can't return a value");
				}
				return Value{};
		}

		if (!res.is_return){
				throw std::runtime_error("Function ended without returning a value");
		}

		Value returned = convertTo(function->function_type, std::move(res.value));
		if (!MatchesType(function->function_type, returned)){
				typeMismatch("the return type", function->function_type, returned, nullptr);
		}

		return returned;

}

// Writes its arguments separated by spaces, then a newline.
Value print(const ricc::Vector<ricc::unique_ptr<Expression>>& arguments, Environment& env){

		std::string line;
		for (std::size_t i{}; i < arguments.size(); ++i){
				if (i > 0){
						line += ' ';
				}
				line += display(eval(*arguments[i],env));
		}
		*output << line << '\n';
		return Value{};
}

// && and || only evaluate the right side when it can change the answer
Value evalLogical(const InfixExpression& node, Environment& env){

		const auto operand = [&](const Expression& side){
				const Value value = eval(side,env);
				if (!ricc::holds_alternative<bool>(value)){
						throw std::runtime_error(std::string("Invalid operand for '") + node.token.text.c_str() + "': needs a bool");
				}
				return ricc::get<bool>(value);
		};
		const bool left = operand(*node.left);
		const bool decides = node.token.tokentype == TokenType::OR;
		return Value{left == decides ? left : operand(*node.right)};
}


Value eval(const Node& node, Environment& env){

		return withLocation(node, [&]{ return evalNode(node, env); });
}

private:

Value evalNode(const Node& node, Environment& env){

		if (const auto* ptr = as<IntegerLiteral>(node)){
				return Value{ptr->value};
		}
		else if(const auto* ptr = as<Boolean>(node)){
				return Value{ptr->value};
		}
		else if(const auto* ptr = as<CallExpression>(node)){
				return evalCallExpression(ptr, env); 
		}
		else if(const auto* ptr = as<Identifier>(node)){
				auto bind =	env.Get(ptr->value);
				if (!bind){

						throw std::runtime_error("could not find name " + quoted(ptr->value));
				}
				else if(!bind->value){
						throw std::runtime_error(quoted(ptr->value) + " has no value associated with it yet");
				}
				return bind->value.value();
		}
		else if(const auto* ptr = as<Program>(node)){
				const auto result = evalStatement(ptr->statements,env);

				if (result.is_return){

						throw std::runtime_error("Return should be in function");
				}

				return result.value;
				
		}
		else if(const auto* ptr = as<ExpressionStatement>(node)){
				if (!ptr->expr){
						throw std::runtime_error("Invalid expression statement");
				}
				return eval(*ptr->expr,env);
		}
		else if(const auto* ptr = as<PrefixExpression>(node)){
				if (!ptr->right){
						throw std::runtime_error("Invalid prefix operand");
				}
				const auto right = eval(*ptr->right,env);
				return evalPrefixExpression(ptr->token,right);
		}
		else if (const auto* ptr = as<InfixExpression>(node)){
				if (!ptr->left || !ptr->right){
						throw std::runtime_error("Invalid infix operands");
				}
				if (ptr->token.tokentype == TokenType::AND || ptr->token.tokentype == TokenType::OR){
						return evalLogical(*ptr,env);
				}
				const auto left = eval(*ptr->left,env);

				const auto right = eval(*ptr->right,env);

				return evalInfixExpression(ptr->token,left,right);
		}
		// each dynamic_cast costs time, so the less common literals come last
		else if(const auto* ptr = as<DoubleLiteral>(node)){
				return Value{ptr->value};
		}
		else if(const auto* ptr = as<StringLiteral>(node)){
				return Value{ptr->token.text};
		}
		else if(const auto* ptr = as<FloatLiteral>(node)){
				return Value{ptr->value};
		}
		else{
				throw std::runtime_error("Unrecognised ast");
		}
}

};	
