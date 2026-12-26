#include "diagnostics.hpp"
#include "evaluator.hpp"
#include "lexer.hpp"
#include "object.hpp"
#include "parser.hpp"

#include <exception>
#include <fstream>
#include <iostream>
#include <istream>
#include <sstream>
#include <string>
#include <string_view>
#include <unistd.h>
#include <variant>

Value run(std::string_view source, Evaluator& evaluator, Environment& environment){

		Parser parser{Lexer(source)};
		auto program = parser.ParseProgram();
		if (program->statements.empty()){
				return Value{};
		}
		return evaluator.eval(*program,environment);
}

int runFile(const char* path){

		std::ifstream file(path);
		std::ostringstream content;
		if (!file || !(content << file.rdbuf())){
				std::cerr << "error: can't read " << path << '\n';
				return 1;
		}
		const std::string source = content.str();

		Evaluator evaluator;
		Environment environment;
		try{
				run(source,evaluator,environment);
		}
		catch (const std::exception& error){
				std::cout.flush();
				std::cerr << formatError(error,source,path);
				return 1;
		}
		return 0;
}

// Reads one entry: a line, plus the lines after it while a '{' is still open,
// so functions can be written over several lines. False at end of input.
bool readEntry(std::istream& input, std::string& source, bool interactive){

		source.clear();
		std::string line;
		int open_braces{};

		if (interactive){
				std::cout << ">> " << std::flush;
		}
		while (std::getline(input, line)){

				// lexing skips braces inside strings and comments
				Lexer lexer(line);
				for (Token token = lexer.nextToken(); token.tokentype != TokenType::ENDOFFILE; token = lexer.nextToken()){
						if (token.tokentype == TokenType::LBRAC){
								++open_braces;
						}
						else if (token.tokentype == TokenType::RBRAC){
								--open_braces;
						}
				}
				source += line;
				source += '\n';
				if (open_braces <= 0){
						return true;
				}
				if (interactive){
						std::cout << ".. " << std::flush;
				}
		}
		return !source.empty();
}

int runPrompt(){

		const bool interactive = isatty(STDIN_FILENO);
		if (interactive){
				std::cout << "ricc - type a statement, or press Ctrl+D to leave\n";
		}

		Evaluator evaluator;
		Environment environment;
		std::string source;
		while (readEntry(std::cin,source,interactive)){
				try{
						const Value value = run(source,evaluator,environment);
						if (!ricc::holds_alternative<std::monostate>(value)){
								std::cout << Inspect(value) << '\n';
						}
				}
				catch (const std::exception& error){
						std::cout.flush();
						std::cerr << formatError(error,source,"input");
				}
		}
		if (interactive){
				std::cout << '\n';
		}
		return 0;
}

int main(int argc, char** argv){

		const std::string_view argument = argc > 1 ? argv[1] : "";
		if (argc > 2 || argument == "-h" || argument == "--help"){
				std::cout << "usage: ricc [file]\n\nRuns a program, or starts a prompt when no file is given.\n";
				return argc > 2 ? 2 : 0;
		}
		return argc == 2 ? runFile(argv[1]) : runPrompt();
}
