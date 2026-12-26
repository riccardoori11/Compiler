#pragma once
#include "token.hpp"
#include <stdexcept>
#include <string>
#include <string_view>

// A parse or runtime error that knows where in the source it happened.
// what() is the plain message; line 0 means the position is unknown.
class LanguageError: public std::runtime_error{

public:

		int line{};
		int column{};

		LanguageError(const std::string& message, int line, int column):
				std::runtime_error(message),line(line),column(column)
		{
		}

		LanguageError(const std::string& message, const Token& token):
				LanguageError(message,token.line,token.column)
		{
		}
};

// Renders an error with the source line and a caret under the position:
//
//   error: Type mismatch: 'x' is int, but the value is double
//     --> demo.ricc:3:9
//      |
//    3 | int x = 1.5;
//      |         ^
inline std::string formatError(const std::exception& error, std::string_view source, std::string_view file){

		std::string result = std::string("error: ") + error.what() + "\n";

		const auto* located = dynamic_cast<const LanguageError*>(&error);
		if (!located || located->line <= 0){
				return result;
		}

		const std::string number = std::to_string(located->line);
		result += "  --> " + std::string(file) + ":" + number + ":" + std::to_string(located->column) + "\n";

		std::size_t start{};
		for (int line{1}; line < located->line; ++line){
				const std::size_t newline = source.find('\n', start);
				if (newline == std::string_view::npos){
						return result;
				}
				start = newline + 1;
		}
		std::string_view text = source.substr(start, source.find('\n', start) - start);
		if (text.empty()){
				return result;
		}

		const std::string margin(number.size() + 2, ' ');
		result += margin + "|\n " + number + " | " + std::string(text) + "\n" + margin + "| ";
		for (int column{1}; column < located->column; ++column){
				// copy tabs so the caret lines up however wide they are shown
				const std::size_t index = static_cast<std::size_t>(column - 1);
				result += index < text.size() && text[index] == '\t' ? '\t' : ' ';
		}
		return result + "^\n";
}
