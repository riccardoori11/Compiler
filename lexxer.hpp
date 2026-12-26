#include <ios>
#include <cctype>
#include <utility>
#include <iostream>
#include "token.hpp"
#include "unordered_map.hpp"
#include <string_view>
#pragma once

class lexxer{

private:

		ricc::String input = "";
		std::size_t pos{};

		inline static const ricc::unordered_map<ricc::String, TokenType> keywords{
				{"int", TokenType::INT},
				{"bool", TokenType::BOOL},
				{"double", TokenType::DOUBLE},
				{"return", TokenType::RETURN},
				{"if", TokenType::IF},
				{"else", TokenType::ELSE},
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

		void skip_whiteSpace(){

				while (pos < input.size()
						&& std::isspace(static_cast<unsigned char>(input[pos]))){

						++pos;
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
						return Token(it->second,id);
				}
				
				return Token(TokenType::IDENTIFIER,std::move(id));
		}

		Token readInteger(){
				TokenType curr = TokenType::INTEGER;
				std::size_t start = pos;
				while(pos < input.size() && is_digit(input[pos])){

						++pos;
				}

				if (pos < input.size() && input[pos] == '.'){

						curr = TokenType::FLOAT;
						++pos;
						while(pos < input.size() && is_digit(input[pos])){

						++pos;
				}
				}

				return Token(curr, input.substr(start,pos-start));
		}
public:

lexxer() = default;

lexxer(std::string_view input):input(input.data(), input.size()){}

Token nextToken(){
				
		while(pos< input.size()){

				skip_whiteSpace();

				if (pos >= input.size()){
						return Token(TokenType::ENDOFFILE,{});
				}

				if (is_letter(input[pos])){
						return readIdentifier();
						
				}
				else if (is_digit(input[pos])){
						return readInteger();
				}
				std::size_t start = pos;
				pos++;
				
				switch (input[start]){
						case '=':
								if (pos < input.size() && input[pos] == '='){
										pos++;
										return {Token(TokenType::COMPARE, input.substr(start,2))}; 
								}
								else{
										return {Token(TokenType::EQUAL, input.substr(start,1))};
								}
								
						case '+':
								return {Token(TokenType::PLUS, input.substr(start,1))};

						case '-':
								return {Token(TokenType::MINUS, input.substr(start,1))};

						case ';':
								return {Token(TokenType::SEMICOLON, input.substr(start,1))};
						case '*':
								return {Token(TokenType::MULTIPLICATION, input.substr(start,1))};
						case '/':
								return {Token(TokenType::DIVISION, input.substr(start,1))};
						case '<':
								return {Token(TokenType::LESS, input.substr(start,1))};
						case '>':
								return {Token(TokenType::GREATER, input.substr(start,1))};
						case '!':
								return {Token(TokenType::NOT, input.substr(start,1))};
						case ')':
								return {Token(TokenType::RPARENT, input.substr(start,1))};
						case '(':
								return {Token(TokenType::LPARENT, input.substr(start,1))};
						case '{':
								return {Token(TokenType::LBRAC, input.substr(start,1))};
						case '}':
								return {Token(TokenType::RBRAC, input.substr(start,1))};
						case ',':
								return {Token(TokenType::COMMA, input.substr(start,1))};
						default:
								return {Token(TokenType::ILLEGAL, input.substr(start,1))};
						
				}

		}

		return Token(TokenType::ENDOFFILE,{});
		}
		};



