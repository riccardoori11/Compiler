#pragma once
#include <cctype>
#include <string_view>
#include <utility>
#include "token.hpp"
#include "unordered_map.hpp"

// Turns source text into tokens, one nextToken() call at a time.
class Lexer{

private:

		ricc::String input = "";
		std::size_t pos{};
		int line{1};
		std::size_t line_start{};

		inline static const ricc::unordered_map<ricc::String, TokenType> keywords{
				{"int", TokenType::INT},
				{"bool", TokenType::BOOL},
				{"double", TokenType::DOUBLE},
				{"string", TokenType::STRING},
				{"void", TokenType::VOID},
				{"return", TokenType::RETURN},
				{"if", TokenType::IF},
				{"else", TokenType::ELSE},
				{"while", TokenType::WHILE},
				{"true", TokenType::TRUE},
				{"false", TokenType::FALSE}
		};

		static constexpr bool is_digit(char c){

				return c >= '0' && c <= '9';
		}
		static constexpr bool is_letter(char c){
				return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
		}

		static constexpr bool is_identifier(char c){
				return is_letter(c) || is_digit(c);
		}

		bool next_is(char c, std::size_t offset = 0) const{
				return pos + offset < input.size() && input[pos + offset] == c;
		}

		// whitespace and // comments
		void skipIgnored(){

				while (pos < input.size()){
						if (std::isspace(static_cast<unsigned char>(input[pos]))){
								if (input[pos] == '\n'){
										++line;
										line_start = pos + 1;
								}
								++pos;
						}
						else if (next_is('/') && next_is('/',1)){
								while (pos < input.size() && input[pos] != '\n'){
										++pos;
								}
						}
						else{
								return;
						}
				}
		}

		Token readIdentifier(){

				std::size_t start = pos;
				++pos;
				while (pos< input.size() && is_identifier(input[pos])){
						++pos;
				}

				ricc::String id{input.substr(start,pos-start)};

				auto it = keywords.find(id);
				if (it != keywords.end()){
						return Token(it->second,std::move(id));
				}

				return Token(TokenType::IDENTIFIER,std::move(id));
		}

		Token readNumber(){
				TokenType curr = TokenType::INTEGER;
				std::size_t start = pos;
				while(pos < input.size() && is_digit(input[pos])){

						++pos;
				}

				if (next_is('.')){

						curr = TokenType::FLOAT;
						++pos;
						while(pos < input.size() && is_digit(input[pos])){

								++pos;
						}
				}

				return Token(curr, input.substr(start,pos-start));
		}

		// The token holds the text with escapes already replaced. A string that
		// isn't closed on its line, or has an unknown escape, is an ILLEGAL token.
		Token readString(){

				std::size_t start = pos;
				++pos;
				ricc::String text;
				while (pos < input.size() && input[pos] != '"' && input[pos] != '\n'){

						char c = input[pos++];
						if (c == '\\' && pos < input.size()){
								switch (input[pos++]){
										case 'n': c = '\n'; break;
										case 't': c = '\t'; break;
										case '"': c = '"'; break;
										case '\\': c = '\\'; break;
										default: return Token(TokenType::ILLEGAL, "\\");
								}
						}
						text.pushBack(c);
				}
				if (!next_is('"')){
						return Token(TokenType::ILLEGAL, input.substr(start,1));
				}
				++pos;
				return Token(TokenType::STRING_LITERAL, std::move(text));
		}

		Token symbol(TokenType type, std::size_t length = 1){
				std::size_t start = pos;
				pos += length;
				return Token(type, input.substr(start,length));
		}

		// "==" is one token, but "=" on its own is another
		Token symbolOrPair(char second, TokenType pair, TokenType single){
				return next_is(second,1) ? symbol(pair,2) : symbol(single);
		}

		Token readToken(){

				if (pos >= input.size()){
						return Token(TokenType::ENDOFFILE,{});
				}
				if (is_letter(input[pos])){
						return readIdentifier();
				}
				if (is_digit(input[pos])){
						return readNumber();
				}

				switch (input[pos]){
						case '"': return readString();
						case '=': return symbolOrPair('=', TokenType::COMPARE, TokenType::EQUAL);
						case '!': return symbolOrPair('=', TokenType::NOT_EQUAL, TokenType::NOT);
						case '<': return symbolOrPair('=', TokenType::LESS_EQUAL, TokenType::LESS);
						case '>': return symbolOrPair('=', TokenType::GREATER_EQUAL, TokenType::GREATER);
						case '&': return symbolOrPair('&', TokenType::AND, TokenType::ILLEGAL);
						case '|': return symbolOrPair('|', TokenType::OR, TokenType::ILLEGAL);
						case '+': return symbol(TokenType::PLUS);
						case '-': return symbol(TokenType::MINUS);
						case '*': return symbol(TokenType::MULTIPLICATION);
						case '/': return symbol(TokenType::DIVISION);
						case '%': return symbol(TokenType::MODULO);
						case ';': return symbol(TokenType::SEMICOLON);
						case ',': return symbol(TokenType::COMMA);
						case '(': return symbol(TokenType::LPARENT);
						case ')': return symbol(TokenType::RPARENT);
						case '{': return symbol(TokenType::LBRAC);
						case '}': return symbol(TokenType::RBRAC);
						default: return symbol(TokenType::ILLEGAL);
				}
		}

public:

		Lexer() = default;

		Lexer(std::string_view input):input(input.data(), input.size()){}

		Token nextToken(){

				skipIgnored();
				const int column = static_cast<int>(pos - line_start) + 1;
				Token token = readToken();
				token.line = line;
				token.column = column;
				return token;
		}
};
