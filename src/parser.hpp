#pragma once

#include "lexer.hpp"
#include "ast.hpp"
#include "depth_guard.hpp"
#include "diagnostics.hpp"
#include "token.hpp"
#include <algorithm>
#include <charconv>
#include <iostream>
#include <limits>
#include <string>
#include <memory>
#include "unique_ptr.hpp"
#include "vector.hpp"
#include "optional.hpp"
#include <optional>
#include <stdexcept>
#include "unordered_map.hpp"
#include <utility>
#include <vector>



enum Precedence{

		LOWEST,
		LOGICAL_OR,
		LOGICAL_AND,
		COMPARE,
		LESSGREATER,
		SUM,
		PRODUCT,
		PREFIX,
		CALL

};
class Parser{

private:
		Lexer l;
		Token curr_tok;
		Token next_tok;

		static constexpr std::size_t MAX_DEPTH{2000};
		// a + b + c + ... nests to the left without recursing in the parser
		static constexpr std::size_t MAX_OPERATORS{5000};
		std::size_t depth{};

		// Errors point at a token. A token the lexer rejected is the real problem,
		// whatever the parser was hoping to find there.
		[[noreturn]] void fail(const std::string& message, const Token& at) const{

				if (at.tokentype == TokenType::ILLEGAL){
						if (at.text == "\""){
								throw LanguageError("Unterminated string", at);
						}
						if (at.text == "\\"){
								throw LanguageError("Unknown escape in string (use \\n, \\t, \\\" or \\\\)", at);
						}
						throw LanguageError(std::string("Unexpected character '") + at.text.c_str() + "'", at);
				}
				throw LanguageError(message, at);
		}

		// Moves onto the ';' that must come next. If it's missing, points just
		// after the current token, where it should have been.
		void expectSemicolon(const std::string& message){

				if (!next_type_is(TokenType::SEMICOLON)){
						Token at = next_tok;
						if (at.tokentype != TokenType::ILLEGAL && curr_tok.line > 0){
								at.line = curr_tok.line;
								at.column = curr_tok.column + static_cast<int>(curr_tok.text.size());
								if (curr_tok.tokentype == TokenType::STRING_LITERAL){
										at.column += 2;
								}
						}
						fail(message, at);
				}
				nextToken();
		}

		bool isValidVariableType(TokenType type){

				switch (type){

						case TokenType::INT:
						case TokenType::DOUBLE:
						case TokenType::BOOL:
						case TokenType::STRING:
								return true;
						default:
								return false;
				}
		}

		void nextToken(){

				curr_tok = std::move(next_tok);
				next_tok = l.nextToken();
		}

		Precedence getCurrentPrecedence(){

				return getPrecedence(curr_tok.tokentype); 
		}
		Precedence getPeekPrecedence(){

				return getPrecedence(next_tok.tokentype); 
		}


		Precedence getPrecedence(TokenType type){

				switch(type){
						case TokenType::LPARENT:
								return Precedence::CALL;
						case TokenType::OR:
								return Precedence::LOGICAL_OR;
						case TokenType::AND:
								return Precedence::LOGICAL_AND;
						case TokenType::COMPARE:
						case TokenType::NOT_EQUAL:
								return Precedence::COMPARE;
						case TokenType::LESS:
						case TokenType::GREATER:
						case TokenType::LESS_EQUAL:
						case TokenType::GREATER_EQUAL:
								return Precedence::LESSGREATER;
						case TokenType::MULTIPLICATION:
						case TokenType::MODULO:
								return Precedence::PRODUCT;
						case TokenType::PLUS:
								return Precedence::SUM;
						case TokenType::MINUS:
								return Precedence::SUM;
						case TokenType::DIVISION:
								return Precedence::PRODUCT;
						default:
								return LOWEST;
						
				}
		}

		bool current_type_is(TokenType type){

				return curr_tok.tokentype == type;
		}

		bool next_type_is(TokenType type){

				return next_tok.tokentype == type;
		}

		ricc::unique_ptr<Expression> parseInteger(){

				const char* begin = curr_tok.text.data();
				const char* end = begin + curr_tok.text.size();
				int value2{};
				const auto result = std::from_chars(begin,end,value2);
				if (result.ec == std::errc::result_out_of_range){
						throw std::runtime_error("Integer literal out of range");
				}
				if (result.ec != std::errc{} || result.ptr != end){
						throw std::runtime_error("Invalid integer literal");
				}
				return ricc::make_unique<IntegerLiteral>(curr_tok,value2);
		}

		ricc::unique_ptr<Expression> parseBoolean(){

				bool value2 = curr_tok.tokentype == TokenType::TRUE;
				return ricc::make_unique<Boolean>(curr_tok,value2);

		}

		ricc::unique_ptr<Expression> parseIdentifier(){

				ricc::String value = curr_tok.text;


				return ricc::make_unique<Identifier>(curr_tok,value);
		}

		ricc::unique_ptr<Expression> ParseGroupedExpression(){

				
				nextToken();
				auto right = ParseExpression(Precedence::LOWEST);
				if (!right){
						throw std::runtime_error("Expected expression inside parentheses");
				}
				if (!next_type_is(TokenType::RPARENT)){

						fail("Expected ')'", next_tok);
				}
				nextToken();
				return right;
				
		}

		ricc::optional<ricc::Vector<ricc::unique_ptr<Expression>>> parseCallExpressionArguments(){
				auto args = ricc::Vector<ricc::unique_ptr<Expression>>();

				if (next_type_is(TokenType::RPARENT)){

						nextToken();
						return args;
				}
				nextToken();
				auto callExpre = ParseExpression();
				if (!callExpre){
						throw std::runtime_error("Could not parse call arguments");
				}
				args.push_back(std::move(callExpre));
				
				if (next_type_is(TokenType::RPARENT)){
						nextToken();
						return args;
				}
				while (true){

						nextToken();
						if (!current_type_is(TokenType::COMMA)){
								fail("Expected ',' or ')' between arguments", curr_tok);
						}
						nextToken();
						callExpre = ParseExpression();
						if (!callExpre){
								throw std::runtime_error("Could not parse call arguments");
						}
						args.push_back(std::move(callExpre));
						if (next_type_is(TokenType::RPARENT)){
								break;
						}
						
						if (!next_type_is(TokenType::COMMA)){
								fail("Expected ',' or ')' between arguments", next_tok);
						}

				}
				nextToken();

				return ricc::optional<ricc::Vector<ricc::unique_ptr<Expression>>>(std::move(args));
		}

		ricc::unique_ptr<Expression> parseCallEXpression(ricc::unique_ptr<Expression> function){
				if (!function){
						throw std::runtime_error("Expected a callee before '('");
				}
				auto declaration = ricc::make_unique<CallExpression>(curr_tok,std::move(function));

				declaration ->arguments = parseCallExpressionArguments();

				if (!declaration->arguments){

						throw std::runtime_error("Could not get arguments");
				}

				return declaration;
		}

		ricc::unique_ptr<Expression> ParseDouble(){

				const char* begin = curr_tok.text.data();
				const char* end = begin + curr_tok.text.size();
				double value2{};
				const auto result = std::from_chars(begin,end,value2);
				if (result.ec == std::errc::result_out_of_range){
						throw std::runtime_error("Decimal literal out of range");
				}
				if (result.ec != std::errc{} || result.ptr != end){
						throw std::runtime_error("Invalid decimal literal");
				}
				return ricc::make_unique<DoubleLiteral>(curr_tok,value2);
		}
		
		ricc::unique_ptr<Expression> ParseExpression(Precedence precedence = Precedence::LOWEST){

				DepthGuard guard(depth, MAX_DEPTH, "Expression is nested too deeply");


				ricc::unique_ptr<Expression> left;

				switch (curr_tok.tokentype){
				
						case TokenType::INTEGER:
								left = parseInteger();
								break;
						case TokenType::FLOAT:
								left = ParseDouble();
								break;
						case TokenType::IDENTIFIER:
								left = parseIdentifier();
								break;
						case TokenType::NOT:
								left = parsePrefix();
								break;
						case TokenType::MINUS:
								left = parsePrefix();
								break;
						case TokenType::LPARENT:
								left = ParseGroupedExpression();
								break;
						case TokenType::TRUE:
						case TokenType::FALSE:
								left = parseBoolean();
								break;
						case TokenType::STRING_LITERAL:
								left = ricc::make_unique<StringLiteral>(curr_tok);
								break;

						default:
								fail("Expected expression", curr_tok);
				}

				/*Keep extending the left*/

				if (!left){
						throw std::runtime_error("Expected expression");
				}

		std::size_t operators{};
		while(!next_type_is(TokenType::SEMICOLON) && precedence < getPeekPrecedence()){
				if (++operators > MAX_OPERATORS){
						throw std::runtime_error("Expression is too long");
				}
				switch (next_tok.tokentype){
						case TokenType::LPARENT:
								nextToken();
								left = parseCallEXpression(std::move(left));
								break;
						case TokenType::COMPARE:
						case TokenType::GREATER:
						case TokenType::MULTIPLICATION:
						case TokenType::LESS:
						case TokenType::DIVISION:
						case TokenType::PLUS:
						case TokenType::MINUS:
						case TokenType::MODULO:
						case TokenType::NOT_EQUAL:
						case TokenType::LESS_EQUAL:
						case TokenType::GREATER_EQUAL:
						case TokenType::AND:
						case TokenType::OR:

						nextToken();
						left = parseInfix(std::move(left));
						if (!left){
								throw std::runtime_error("Failed to parse infix expression");
						}
						break;
						default:
								return left;

				}
		}
		return left;
		}


		ricc::unique_ptr<VariableDeclaration> parseVariableDeclaration(Token t){

				auto declaration = ricc::make_unique<VariableDeclaration>(t);

				if (!declaration){

						throw std::runtime_error("Could not parse declaration in VariableDeclaration");
				}

				declaration->name = ricc::make_unique<Identifier>(curr_tok,curr_tok.text);

				if (!next_type_is(TokenType::EQUAL)){

						if (next_type_is(TokenType::SEMICOLON)){

								declaration->value = nullptr;
								nextToken();
								return declaration;
						}
						else{

								fail("Expected '=' or ';' after variable name", next_tok);
						}
						
				}
				nextToken();
				nextToken();

				declaration->value = ParseExpression();
				expectSemicolon("Expected ';' after declaration");
				return declaration;


		}


		ricc::unique_ptr<Expression> parseInfix(ricc::unique_ptr<Expression> left){

				if (!left){
						throw std::runtime_error("Expected left operand");
				}
				Token op = curr_tok;

				Precedence p = getCurrentPrecedence();

				nextToken();

				auto right = ParseExpression(p);

				if (!right){

						throw std::runtime_error("Expected right operand");
				}
				return ricc::make_unique<InfixExpression>(std::move(op),std::move(left),std::move(right));
		}

		ricc::unique_ptr<Expression> parsePrefix(){
				Token op = curr_tok;
				nextToken();
				// The minimum signed value has no representable positive int magnitude.
				// Recognize its directly negated literal before ordinary int conversion.
				if (op.tokentype == TokenType::MINUS && current_type_is(TokenType::INTEGER)
						&& getPeekPrecedence() <= Precedence::PREFIX){
						unsigned int magnitude{};
						const char* begin = curr_tok.text.data();
						const char* end = begin + curr_tok.text.size();
						const auto result = std::from_chars(begin,end,magnitude);
						constexpr unsigned int minimum_magnitude =
								static_cast<unsigned int>(std::numeric_limits<int>::max()) + 1U;
						if (result.ec == std::errc{} && result.ptr == end && magnitude == minimum_magnitude){
								Token literal{TokenType::INTEGER, op.text + curr_tok.text};
								return ricc::make_unique<IntegerLiteral>(std::move(literal), std::numeric_limits<int>::min());
						}
				}
				/*
				 * So we dont treat - as sum
				 * */
				auto right = ParseExpression(Precedence::PREFIX);

				if (!right){
						throw std::runtime_error("Could not find the right side of prefix");
				}

				return ricc::make_unique<PrefixExpression>(std::move(op),std::move(right));
		}
		

		ricc::unique_ptr<Return> parseReturn(){

				auto declaration = ricc::make_unique<Return>(curr_tok);
				if (next_type_is(TokenType::SEMICOLON)){

						fail("Expected expression after 'return'", next_tok);
				}
				nextToken();

				declaration->Returnvalue = ParseExpression();
				expectSemicolon("Expected ';' after return value");
				return declaration;
				
		}

		ricc::unique_ptr<BlockStatements> parseBlockStatement(){


				auto block_statement = ricc::make_unique<BlockStatements>();


				nextToken();
				while (!current_type_is(TokenType::ENDOFFILE) && !current_type_is(TokenType::RBRAC)){
						 
						auto statement = parseStatement();

						if (!statement){
								throw std::runtime_error("Failed to parse statement in block");
						}
						block_statement->Block_Statements.push_back(std::move(statement));
						nextToken();
				}
				if (!current_type_is(TokenType::RBRAC)){
						fail("Expected '}' to close the block", curr_tok);
				}
				return block_statement;
		}
		ricc::unique_ptr<IfStatement> parseIfStatement(){


				auto declaration = ricc::make_unique<IfStatement>(curr_tok);

				if (!next_type_is(TokenType::LPARENT)){

						fail("Expected '(' after 'if'", next_tok);
				}

				nextToken();
				declaration->condition = ParseExpression(LOWEST);

				if (!declaration->condition){
						throw std::runtime_error("Expected a condition");
				}
				nextToken();
				if (!current_type_is(TokenType::LBRAC)){
						fail("Expected '{' after if condition", curr_tok);
				}
				declaration->Consequence = parseBlockStatement();
				if (!declaration->Consequence){
						throw std::runtime_error("Expected a block after the condition");
				}
				if (next_type_is(TokenType::ELSE)){
						nextToken();

						// else if: an else block that holds just the next if
						if (next_type_is(TokenType::IF)){
								DepthGuard guard(depth, MAX_DEPTH, "Statement is nested too deeply");
								nextToken();
								declaration->Alternative = ricc::make_unique<BlockStatements>();
								declaration->Alternative->Block_Statements.push_back(parseIfStatement());
								return declaration;
						}
						if (!next_type_is(TokenType::LBRAC)){
								fail("Expected '{' after 'else'", next_tok);
						}
						nextToken();
						declaration->Alternative = parseBlockStatement();

				}

				return declaration;
		}

		ricc::unique_ptr<WhileStatement> parseWhileStatement(){

				auto loop = ricc::make_unique<WhileStatement>(curr_tok);
				if (!next_type_is(TokenType::LPARENT)){
						fail("Expected '(' after 'while'", next_tok);
				}
				nextToken();
				loop->condition = ParseExpression();
				nextToken();
				if (!current_type_is(TokenType::LBRAC)){
						fail("Expected '{' after while condition", curr_tok);
				}
				loop->body = parseBlockStatement();
				return loop;
		}

		ricc::unique_ptr<AssignmentStatement> parseAssignment(){

				auto name = ricc::make_unique<Identifier>(curr_tok,curr_tok.text);
				nextToken();
				nextToken();
				auto value = ParseExpression();
				expectSemicolon("Expected ';' after assignment");
				return ricc::make_unique<AssignmentStatement>(std::move(name),std::move(value));
		}

		/*Might be empty parameter*/
		ricc::optional<ricc::Vector<ricc::unique_ptr<FunctionParameters>>> parseFunctionParameters(){

				
				ricc::Vector<ricc::unique_ptr<FunctionParameters>> parameters;

				if (next_type_is(TokenType::RPARENT)){
						nextToken();

						return ricc::Vector<ricc::unique_ptr<FunctionParameters>>{};
				}
				
				while (true){
						nextToken();

						if (!isValidVariableType(curr_tok.tokentype)){

								return ricc::nullopt;
						}
						auto bindType = curr_tok;

						nextToken();

						if (!current_type_is(TokenType::IDENTIFIER)){

								return ricc::nullopt;
						}

						auto name = ricc::make_unique<Identifier>(curr_tok,curr_tok.text);

						parameters.push_back(ricc::make_unique<FunctionParameters>(std::move(bindType),std::move(name)));

						if (next_type_is(TokenType::RPARENT)){

								nextToken();
								break;
						}
						/*Invalid call*/
						if (!next_type_is(TokenType::COMMA)){
								return ricc::nullopt;

						}

						nextToken();
				}

				return ricc::optional<ricc::Vector<ricc::unique_ptr<FunctionParameters>>>(std::move(parameters));

		}

		ricc::unique_ptr<Statement> parseFunctionLit(Token return_type){


				auto declaration = ricc::make_unique<FunctionLiteral>(curr_tok);
				declaration->name = ricc::make_unique<Identifier>(curr_tok,curr_tok.text);
				declaration->type = return_type.tokentype;

				nextToken();

				if (!current_type_is(TokenType::LPARENT)){

						fail("Expected '(' after function name", curr_tok);
				}


				auto parameters = parseFunctionParameters();
				if (!parameters){
						fail("Expected a parameter like 'int x'", curr_tok);
				}

				declaration->Parameters = std::move(*parameters);
				if (!current_type_is(TokenType::RPARENT)){
						fail("Expected ')' after parameters", curr_tok);
				}
				nextToken();
				if (!current_type_is(TokenType::LBRAC)){

						fail("Expected '{' before the function body", curr_tok);
				}

				
				declaration->FunctionBody = ricc::shared_ptr<BlockStatements>(parseBlockStatement().release());


				return declaration;

		}

		ricc::unique_ptr<Statement> parseTypedStatement(){

				Token type = curr_tok;

				if (!next_type_is(TokenType::IDENTIFIER)){

						fail("Expected an identifier after type", next_tok);
				}
				Token returnType = curr_tok;
				nextToken();
				if (next_type_is(TokenType::LPARENT)){

						return parseFunctionLit(returnType);
				}
				if (returnType.tokentype == TokenType::VOID){
						fail("Only functions can be void", returnType);
				}

						return parseVariableDeclaration(returnType);

				}

				ricc::unique_ptr<Statement> parseExpressionStatement(){


						auto statement = ricc::make_unique<ExpressionStatement>(curr_tok);

						statement->expr = ParseExpression();
						/*add(1,2);
						 * after parsing add(1,2) take over ;
						 * */

						if (!statement->expr){
								throw std::runtime_error("Could not parse expression of expressionStatement");
						}

						expectSemicolon("Expected ';' after expression");

						return statement;
						
				}
				ricc::unique_ptr<Statement> parseStatement(){

						DepthGuard guard(depth, MAX_DEPTH, "Statement is nested too deeply");

						switch (curr_tok.tokentype){

								case TokenType::INT:
								case TokenType::DOUBLE:
								case TokenType::BOOL:
								case TokenType::STRING:
								case TokenType::VOID:
										return parseTypedStatement();
								case TokenType::RETURN:
										return parseReturn();
								case TokenType::IF:
										return parseIfStatement();
								case TokenType::WHILE:
										return parseWhileStatement();
								case TokenType::IDENTIFIER:
										if (next_type_is(TokenType::EQUAL)){
												return parseAssignment();
										}
										return parseExpressionStatement();
								default:
										return parseExpressionStatement();
						}
				}

		public:


				Parser(Lexer lexer):l(std::move(lexer)),curr_tok(l.nextToken()),next_tok(l.nextToken())
				{

				}
				ricc::unique_ptr<Program> ParseProgram(){

						try{
								return parseStatements();
						}
						catch (const LanguageError&){
								throw;
						}
						catch (const std::runtime_error& error){
								throw LanguageError(error.what(), curr_tok);
						}
				}

		private:

				ricc::unique_ptr<Program> parseStatements(){

						auto program = ricc::make_unique<Program>();

						while (!current_type_is(TokenType::ENDOFFILE)){

								auto statement = parseStatement(); 
								if (!statement){
										throw std::runtime_error("Failed to parse statement");
								}
								program->statements.push_back(std::move(statement));
								nextToken();
						}

						return program;

				}
};
