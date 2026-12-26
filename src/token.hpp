#include <string>
#include "string.hpp"

#pragma once

enum class TokenType{

		IDENTIFIER,
		EQUAL,
		INTEGER,
		PLUS,
		MINUS,
		SEMICOLON,
		ENDOFFILE,
		ILLEGAL,
		MULTIPLICATION,
		INT,
		BOOL,
		COMPARE,
		DOUBLE,
		RETURN,
		LESS,
		GREATER,
		DIVISION,
		NOT,
		LPARENT,
		RPARENT,
		LBRAC,
		RBRAC,
		FUNCTION,
		IF,
		ELSE,
		COMMA,
		FLOAT,
		TRUE,
		FALSE,
		STRING,
		STRING_LITERAL,
		VOID,
		WHILE,
		NOT_EQUAL,
		LESS_EQUAL,
		GREATER_EQUAL,
		AND,
		OR,
		MODULO,
};



struct Token{

		TokenType tokentype;
		ricc::String text;
		// position in the source, counted from 1; 0 if the token wasn't lexed
		int line{};
		int column{};
		
		Token(TokenType tokentype, ricc::String text):tokentype(tokentype),text(std::move(text)){};

};



