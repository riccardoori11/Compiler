
#include "object.hpp"
#include <format>
#include <memory>
#include <string_view>
#include <type_traits>
#include <variant>

std::string Inspect(const Value& value){

		return ricc::visit([](const auto& item) -> std::string{

						using T = std::remove_cvref_t<decltype(item)>;

						if constexpr(std::is_same_v<T, std::monostate>){

								return "null";
						}

						else if constexpr (std::is_same_v<T, ricc::shared_ptr<FunctionObj>>) {
								return "function";
						}
						else if constexpr (std::is_same_v<T, ricc::String>) {
								std::string quoted = "\"";
								for (std::size_t i{}; i < item.size(); ++i){
										switch (item[i]){
												case '\n': quoted += "\\n"; break;
												case '\t': quoted += "\\t"; break;
												case '"': quoted += "\\\""; break;
												case '\\': quoted += "\\\\"; break;
												default: quoted += item[i];
										}
								}
								return quoted + "\"";
						}
						else{
								return std::format("{}",item);
						}
						},value);
}

std::string_view type(const Value& value){

		return ricc::visit([](const auto& item) -> std::string_view{
						using TYPE_NORM = std::remove_cvref_t<decltype(item)>;
				if constexpr (std::is_same_v<TYPE_NORM, int>){
						return "int";
				}
				else if constexpr (std::is_same_v<TYPE_NORM, std::monostate>) {
						return "NULL";
				}
				else if constexpr (std::is_same_v<TYPE_NORM, float>) {
						return "float";
				}
				else if constexpr (std::is_same_v<TYPE_NORM, double>) {
						return "double";
				}
				else if constexpr (std::is_same_v<TYPE_NORM, ricc::shared_ptr<FunctionObj>>) {
						return "function";
				}
				else if constexpr (std::is_same_v<TYPE_NORM, ricc::String>) {
						return "string";
				}
				else{
						return "bool";
				}
						},value);
}

std::string display(const Value& value){

		if (const auto* text = ricc::get_if<ricc::String>(&value)){
				return std::string(text->data(), text->size());
		}
		return Inspect(value);
}

std::string_view typeName(TokenType type){

		switch (type){
				case TokenType::INT: return "int";
				case TokenType::DOUBLE: return "double";
				case TokenType::BOOL: return "bool";
				case TokenType::STRING: return "string";
				case TokenType::VOID: return "void";
				case TokenType::FUNCTION: return "function";
				default: return "unknown";
		}
}
