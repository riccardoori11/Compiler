#pragma once

#include "lexxer.hpp"
#include <assert.h>
#include "ast.hpp"
#include "depth_guard.hpp"
#include "token.hpp"
#include <algorithm>
#include <charconv>
#include <execution>
#include <iostream>
#include <limits>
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
		COMPARE,
		LESSGREATER,
		SUM,
		PRODUCT,
		PREFIX,
		CALL

};
class Parser{

private:
		lexxer l;
		Token curr_tok;
		Token next_tok;

		static constexpr std::size_t MAX_DEPTH{2000};
		// a + b + c + ... nests to the left without recursing in the parser
		static constexpr std::size_t MAX_OPERATORS{5000};
		std::size_t depth{};

		void printCurrToken(){

				std::cout << curr_tok.text << std::endl;
		}

		void printNextToken(){

				std::cout << next_tok.text << std::endl;
		}

		bool isValidVariableType(TokenType type){

				switch (type){

						case TokenType::INT:
						case TokenType::DOUBLE:
						case TokenType::BOOL:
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
						case TokenType::COMPARE:
								return Precedence::COMPARE;
						case TokenType::LESS:
								return Precedence::LESSGREATER;
						case TokenType::GREATER:
								return Precedence::LESSGREATER;
						case TokenType::MULTIPLICATION:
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
				return ricc::make_unique<Integer_Liter>(curr_tok,value2);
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

				
			//	std::cout << "Eneterd" << std::endl;
			//	std::cout << curr_tok.text << std::endl;
				nextToken();
				auto right = ParseExpression(Precedence::LOWEST);
				if (!right){
						//std::cout << "Entered ParseGroupedExpression" << std::endl;
						throw std::runtime_error("Expected expression inside parentheses");
				}
				if (!next_type_is(TokenType::RPARENT)){

						throw std::runtime_error("Expected ')' after grouped expression");
				}
				nextToken();
				//std::cout << curr_tok.text << std::endl;
				return right;
				
		}

		ricc::optional<ricc::Vector<ricc::unique_ptr<Expression>>> parseCallExpressionArguments(){
				//std::cout << "Parsing callExpression Arguments" << std::endl;
				auto args = ricc::Vector<ricc::unique_ptr<Expression>>();

				if (next_type_is(TokenType::RPARENT)){

						nextToken();
						return args;
				}
				nextToken();
				auto callExpre = ParseExpression();
				if (!callExpre){
						throw std::runtime_error("Failed to parse callExpressionArguments");
				}
				args.push_back(std::move(callExpre));
				
				if (next_type_is(TokenType::RPARENT)){
						nextToken();
						return args;
				}
				while (true){

						nextToken();
						if (!current_type_is(TokenType::COMMA)){
								throw std::runtime_error("Wrong Token");
						}
						nextToken();
						callExpre = ParseExpression();
						if (!callExpre){
								throw std::runtime_error("Failed to parse callExpressionArguments");
						}
						args.push_back(std::move(callExpre));
						if (next_type_is(TokenType::RPARENT)){
								break;
						}
						
						if (!next_type_is(TokenType::COMMA)){

								return ricc::nullopt;
						}

				}
				nextToken();

				return ricc::optional<ricc::Vector<ricc::unique_ptr<Expression>>>(std::move(args));
		}

		ricc::unique_ptr<Expression> parseCallEXpression(ricc::unique_ptr<Expression> function){
				//std::cout << "Parsing call expression" << std::endl;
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
				return ricc::make_unique<DoubleLiter>(curr_tok,value2);
		}
		
		ricc::unique_ptr<Expression> ParseExpression(Precedence precedence = Precedence::LOWEST){

				DepthGuard guard(depth, MAX_DEPTH, "Expression is nested too deeply");

				//std::cout << curr_tok.text << std::endl;

				ricc::unique_ptr<Expression> left;

				switch (curr_tok.tokentype){
				
						case TokenType::INTEGER:
								left = parseInteger();
								break;
						case TokenType::FLOAT:
								left = ParseDouble();
								break;
						case TokenType::IDENTIFIER:
								//std::cout << "Entered Identifier" << std::endl;
								left = parseIdentifier();
								break;
						case TokenType::NOT:
								left = parsePrefix();
								break;
						case TokenType::MINUS:
								left = parsePrefix();
								break;
						case TokenType::LPARENT:
								//std::cout << "Enterinf Parsed Group Expression" << std::endl;
								left = ParseGroupedExpression();
								break;
						case TokenType::TRUE:
						case TokenType::FALSE:
								left = parseBoolean();
								break;

						default:
								throw std::runtime_error("Expected expression");
				}

				/*Keep extending the left*/

				if (!left){
						throw std::runtime_error("Failed to parse ");
				}

		std::size_t operators{};
		while(!next_type_is(TokenType::SEMICOLON) && precedence < getPeekPrecedence()){
				if (++operators > MAX_OPERATORS){
						throw std::runtime_error("Expression is too long");
				}
				switch (next_tok.tokentype){
						case TokenType::LPARENT:
								//std::cout << "" << std::endl;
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

								throw std::runtime_error("Expected '=' or ';' after variable name");
						}
						
				}
				nextToken();
				nextToken();

				declaration->value = ParseExpression();
				nextToken();
				if (!declaration->value){
						throw std::runtime_error("could not parse value");
				}

				if (!current_type_is(TokenType::SEMICOLON)){

						throw std::runtime_error("Incorrect input");
				}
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
				//std::cout << curr_tok.text << std::endl;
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
								return ricc::make_unique<Integer_Liter>(std::move(literal), std::numeric_limits<int>::min());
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

						throw std::runtime_error("Expected expression after 'return'");
				}
				nextToken();

				declaration->Returnvalue = ParseExpression();
				if (declaration->Returnvalue == nullptr){
						throw std::runtime_error("Invalid return value");
				}
				nextToken();
				if (!current_type_is(TokenType::SEMICOLON)){
						throw std::runtime_error("Invalid input");
				}
				return declaration;
				
		}

		ricc::unique_ptr<BlockStatements> parseBlockStatement(){

				//std::cout << "Entering Block Statement" << std::endl;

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
						throw std::runtime_error("Failed to close Right Bracket");
				}
				return block_statement;
		}
		ricc::unique_ptr<IfStatement> parseIfStatement(){

				//std::cout << "Parsing If Statement" << std::endl;
				//std::cout << curr_tok.text << std::endl;

				auto declaration = ricc::make_unique<IfStatement>(curr_tok);

				if (!next_type_is(TokenType::LPARENT)){

						throw std::runtime_error("Expected '(' after 'if'");
				}

				nextToken();
				declaration->condition = ParseExpression(LOWEST);

				//std::cout << "Finished parsing condition" << std::endl;
/*
				if (!next_type_is(TokenType::RPARENT)){
						//std::cout << "Hi" << std::endl;

						return nullptr;
				}
*/
				if (!declaration->condition){
						throw std::runtime_error("No condition ");
				}
				nextToken();
				if (!current_type_is(TokenType::LBRAC)){
						//std::cout << "Nullpointer" << std::endl;
						throw std::runtime_error("Expected '{' after if condition");
				}
				declaration->Consequence = parseBlockStatement();
				if (!declaration->Consequence){
						throw std::runtime_error("No Consequence");
				}
				if (next_type_is(TokenType::ELSE)){
						//std::cout << "parsing else" << std::endl;
						nextToken();

						if (!next_type_is(TokenType::LBRAC)){
						
								throw std::runtime_error("Expected '{' after 'else'");
						}
						//std::cout << "parsing Alternative" << std::endl;
						//std::cout << curr_tok.text << std::endl;
						nextToken();
						declaration->Alternative = parseBlockStatement();
					//	std::cout << "Finished parsing Alternative" << std::endl;
					//	std::cout << curr_tok.text << std::endl;

				}

				return declaration;
		}

		/*Might be empty parameter*/
		ricc::optional<ricc::Vector<ricc::unique_ptr<FunctionParameters>>> parseFunctionParameters(){

				
				ricc::Vector<ricc::unique_ptr<FunctionParameters>> parameters;

				if (next_type_is(TokenType::RPARENT)){
						nextToken();

						//std::cout << "0 parameters" << std::endl;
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

				//std::cout << "Parsing function Lit" << std::endl;

				auto declaration = ricc::make_unique<FunctionLiteral>(curr_tok);
				//0std::cout << curr_tok.text << std::endl;
				declaration->name = ricc::make_unique<Identifier>(curr_tok,curr_tok.text);
				declaration->type = return_type.tokentype;

				nextToken();

				if (!current_type_is(TokenType::LPARENT)){

						throw std::runtime_error("Expected '(' after function name");
				}

				assert(curr_tok.tokentype == TokenType::LPARENT);

				auto parameters = parseFunctionParameters();
				if (!parameters){
						throw std::runtime_error("Could not parse function parameters");
				}

				declaration->Parameters = std::move(*parameters);
				if (!current_type_is(TokenType::RPARENT)){
						throw std::runtime_error("Missing Right Parentheses");
				}
				nextToken();
				if (!current_type_is(TokenType::LBRAC)){

						throw std::runtime_error("Eror parsing beginning function body");
				}

				
//std::cout << curr_tok.text << std::endl;
				declaration->FunctionBody = ricc::shared_ptr<BlockStatements>(parseBlockStatement().release());

				//std::cout << curr_tok.text << std::endl;

				return declaration;

		}

		ricc::unique_ptr<Statement> parseTypedStatement(){

				Token type = curr_tok;
				//std::cout << type.text << std::endl;

				if (!next_type_is(TokenType::IDENTIFIER)){

						throw std::runtime_error("Expected an identifier after type");
				}
				Token returnType = curr_tok;
				nextToken();
				if (next_type_is(TokenType::LPARENT)){

						return parseFunctionLit(returnType);
				}

						return parseVariableDeclaration(returnType);

				}

				ricc::unique_ptr<Statement> parseExpressionStatement(){

						//std::cout << "Parsing Expression Statement" << std::endl;

						auto statement = ricc::make_unique<ExpressionStatement>(curr_tok);

						statement->expr = ParseExpression();
						/*add(1,2);
						 * after parsing add(1,2) take over ;
						 * */

						if (!statement->expr){
								throw std::runtime_error("Could not parse expression of expressionStatement");
						}

						if (!next_type_is(TokenType::SEMICOLON)){

								throw std::runtime_error("Missing Semicolon");
						}

						nextToken();

						return statement;
						
				}
				ricc::unique_ptr<Statement> parseStatement(){

						DepthGuard guard(depth, MAX_DEPTH, "Statement is nested too deeply");

						switch (curr_tok.tokentype){

								case TokenType::INT:
								case TokenType::DOUBLE:
								case TokenType::BOOL:
										return parseTypedStatement();
								case TokenType::RETURN:
										return parseReturn();
								case TokenType::IF:
										return parseIfStatement();
								default:
										return parseExpressionStatement();
						}
				}

		public:


				Parser(lexxer lexer):l(std::move(lexer)),curr_tok(l.nextToken()),next_tok(l.nextToken())
				{

				}
				ricc::unique_ptr<Program> ParseProgram(){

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

				};



		};


