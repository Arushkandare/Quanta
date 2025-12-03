#pragma once

#include <variant>
#include <vector>
#include <optional>
#include <iostream>
#include <sstream>
#include "./tokenization.hpp"
#include "./arena.hpp"

using namespace std;

// Forward declarations
struct NodeExpr;
struct NodeBinExpr;
struct NodeStmt;

// Terminal node types
struct NodeTermIntLit {
    Token int_lit;
};

struct NodeTermIdent {
    Token ident;
};

struct NodeTermParen {
    NodeExpr* expr;
};

// Binary expression node types
struct NodeBinExprAdd {
    NodeExpr* lhs;
    NodeExpr* rhs;
};

struct NodeBinExprMulti {
    NodeExpr* lhs;
    NodeExpr* rhs;
};

struct NodeBinExprSub {
    NodeExpr* lhs;
    NodeExpr* rhs;
};

struct NodeBinExprDiv {
    NodeExpr* lhs;
    NodeExpr* rhs;
};

struct NodeBinExpr {
    variant<NodeBinExprAdd*, NodeBinExprMulti*, NodeBinExprSub*, NodeBinExprDiv*> var;
};

struct NodeTerm {
    variant<NodeTermIntLit*, NodeTermIdent*, NodeTermParen*> var;
};

struct NodeExpr {
    variant<NodeTerm*, NodeBinExpr*> var;
};

// Statement node types
struct NodeStmtExit {
    NodeExpr* expr;
};

struct NodeStmtLet {
    Token ident;
    NodeExpr* expr;
};

struct NodeScope {
    vector<NodeStmt*> stmts;
};

struct NodeStmtAssign {
    Token ident;
    NodeExpr* expr;
};

struct NodeIfPred;

struct NodeStmtIf {
    NodeExpr* expr;
    NodeScope* scope;
    optional<NodeIfPred*> pred;
};

struct NodeIfPredElif {
    NodeExpr* expr;
    NodeScope* scope;
    optional<NodeIfPred*> pred;
};

struct NodeIfPredElse {
    NodeScope* scope;
};

struct NodeIfPred {
    variant<NodeIfPredElif*, NodeIfPredElse*> var;
};

struct NodeStmt {
    variant<NodeStmtExit, NodeStmtLet, NodeScope*, NodeStmtIf*, NodeStmtAssign*> var;
};

struct NodeProg {
    vector<NodeStmt> stmts;
};

// Error handling structures
struct ParseError {
    string message;
    size_t line;
    size_t column;
    size_t token_index;
};

class Parser {
public:
    explicit Parser(vector<Token> tokens)
        : m_tokens(std::move(tokens)), m_allocator(1024 * 1024 * 4) {
        calculate_line_positions();
    }

    optional<NodeProg> parse_prog() {
        NodeProg prog;
        while (peek().has_value()) {
            if (auto stmt = parse_stmt()) {
                prog.stmts.push_back(*stmt);
            } else {
                return {};
            }
        }
        return prog;
    }

    const vector<ParseError>& get_errors() const {
        return m_errors;
    }

    bool has_errors() const {
        return !m_errors.empty();
    }

private:
    // Line position tracking
    void calculate_line_positions() {
        m_line_positions.push_back(0);
        if (m_tokens.empty()) return;
        
        // For simplicity, we'll track token positions
        // In a real implementation, you'd track character positions from the source
        for (size_t i = 0; i < m_tokens.size(); ++i) {
            m_token_lines.push_back(1); // Default to line 1
            m_token_columns.push_back(1); // Default to column 1
        }
    }

    void add_error(const string& message) {
        size_t line = m_index < m_token_lines.size() ? m_token_lines[m_index] : 1;
        size_t column = m_index < m_token_columns.size() ? m_token_columns[m_index] : 1;
        m_errors.push_back({message, line, column, m_index});
        
        cerr << "Parse error at line " << line << ", column " << column 
             << ": " << message << endl;
    }

    optional<int> bin_pred(TokenType type) {
        switch (type) {
            case TokenType::plus:
            case TokenType::sub:
                return 0;
            case TokenType::star:
            case TokenType::div:
                return 1;
            default:
                return {};
        }
    }

    optional<NodeStmt> parse_stmt() {
        if (!peek().has_value()) {
            return {};
        }

        try {
            // Exit statement
            if (peek_is(TokenType::exit)) {
                if (!peek_is(TokenType::open_paren, 1)) {
                    add_error("Expected '(' after 'exit'");
                    return {};
                }
                
                consume(); // 'exit'
                consume(); // '('

                NodeStmtExit stmt_exit;
                if (auto expr = parse_expr()) {
                    stmt_exit.expr = *expr;
                } else {
                    add_error("Invalid expression in exit statement");
                    return {};
                }

                if (!expect(TokenType::close_paren, "Expected ')' after exit expression")) {
                    return {};
                }
                if (!expect(TokenType::semi, "Expected ';' after exit statement")) {
                    return {};
                }

                return NodeStmt{.var = stmt_exit};
            }

            // Let statement
            if (peek_is(TokenType::let)) {
                if (!peek_is(TokenType::ident, 1)) {
                    add_error("Expected identifier after 'let'");
                    return {};
                }
                if (!peek_is(TokenType::eq, 2)) {
                    add_error("Expected '=' after identifier in let statement");
                    return {};
                }

                consume(); // 'let'
                Token ident = consume(); // identifier
                consume(); // '='

                NodeStmtLet stmt_let;
                stmt_let.ident = ident;

                if (auto expr = parse_expr()) {
                    stmt_let.expr = *expr;
                } else {
                    add_error("Invalid expression in let statement");
                    return {};
                }

                if (!expect(TokenType::semi, "Expected ';' after let statement")) {
                    return {};
                }

                return NodeStmt{.var = stmt_let};
            }

            // Assignment statement
            if (peek_is(TokenType::ident) && peek_is(TokenType::eq, 1)) {
                auto assign = m_allocator.alloc<NodeStmtAssign>();
                assign->ident = consume();
                consume(); // '='

                if (auto expr = parse_expr()) {
                    assign->expr = *expr;
                } else {
                    add_error("Expected expression in assignment");
                    return {};
                }

                if (!expect(TokenType::semi, "Expected ';' after assignment")) {
                    return {};
                }

                return NodeStmt{.var = assign};
            }

            // Scope (block)
            if (peek_is(TokenType::open_curly)) {
                if (auto scope = parse_scope()) {
                    return NodeStmt{.var = *scope};
                } else {
                    add_error("Invalid scope");
                    return {};
                }
            }

            // If statement
            if (peek_is(TokenType::if_)) {
                consume(); // 'if'

                if (!expect(TokenType::open_paren, "Expected '(' after 'if'")) {
                    return {};
                }

                auto stmt_if = m_allocator.alloc<NodeStmtIf>();
                if (auto expr = parse_expr()) {
                    stmt_if->expr = *expr;
                } else {
                    add_error("Invalid expression in if statement");
                    return {};
                }

                if (!expect(TokenType::close_paren, "Expected ')' after if condition")) {
                    return {};
                }

                if (auto scope = parse_scope()) {
                    stmt_if->scope = *scope;
                } else {
                    add_error("Invalid scope in if statement");
                    return {};
                }

                stmt_if->pred = parse_if_pred();
                return NodeStmt{.var = stmt_if};
            }

            // If we reach here, no valid statement was found
            if (peek().has_value()) {
                add_error("Unexpected token: expected statement");
            }
            return {};

        } catch (const exception& e) {
            add_error(string("Exception during parsing: ") + e.what());
            return {};
        }
    }

    optional<NodeScope*> parse_scope() {
        if (!try_consume(TokenType::open_curly).has_value()) {
            add_error("Expected '{' to begin scope");
            return {};
        }

        auto scope = m_allocator.alloc<NodeScope>();
        
        while (peek().has_value() && !peek_is(TokenType::close_curly)) {
            if (auto stmt = parse_stmt()) {
                auto stmt_ptr = m_allocator.alloc<NodeStmt>();
                *stmt_ptr = *stmt;
                scope->stmts.push_back(stmt_ptr);
            } else {
                // Error already reported in parse_stmt
                return {};
            }
        }

        if (!expect(TokenType::close_curly, "Expected '}' to close scope")) {
            return {};
        }

        return scope;
    }

    optional<NodeIfPred*> parse_if_pred() {
        if (try_consume(TokenType::elif)) {
            if (!expect(TokenType::open_paren, "Expected '(' after 'elif'")) {
                return {};
            }

            auto if_pred = m_allocator.alloc<NodeIfPredElif>();
            if (auto expr = parse_expr()) {
                if_pred->expr = *expr;
            } else {
                add_error("Expected expression in elif statement");
                return {};
            }

            if (!expect(TokenType::close_paren, "Expected ')' after elif condition")) {
                return {};
            }

            if (auto scope = parse_scope()) {
                if_pred->scope = *scope;
            } else {
                add_error("Expected scope in elif statement");
                return {};
            }

            if_pred->pred = parse_if_pred();
            auto pred = m_allocator.alloc<NodeIfPred>();
            pred->var = if_pred;
            return pred;
        }

        if (try_consume(TokenType::else_)) {
            auto else_ = m_allocator.alloc<NodeIfPredElse>();
            if (auto scope = parse_scope()) {
                else_->scope = *scope;
            } else {
                add_error("Expected scope in else statement");
                return {};
            }

            auto pred = m_allocator.alloc<NodeIfPred>();
            pred->var = else_;
            return pred;
        }

        return {};
    }

    optional<NodeExpr*> parse_expr(int min_prec = 0) {
        auto term_lhs = parse_term();
        if (!term_lhs.has_value()) {
            return {};
        }

        auto expr_lhs = m_allocator.alloc<NodeExpr>();
        expr_lhs->var = *term_lhs;

        while (true) {
            auto curr_token = peek();
            if (!curr_token.has_value()) {
                break;
            }

            auto prec = bin_pred(curr_token->type);
            if (!prec.has_value() || *prec < min_prec) {
                break;
            }

            Token op = consume();
            int next_min_prec = *prec + 1;
            auto expr_rhs = parse_expr(next_min_prec);
            if (!expr_rhs.has_value()) {
                add_error("Unable to parse right-hand side of binary expression");
                return {};
            }

            auto expr = m_allocator.alloc<NodeBinExpr>();
            auto expr_lhs2 = m_allocator.alloc<NodeExpr>();
            expr_lhs2->var = expr_lhs->var;

            switch (op.type) {
                case TokenType::plus: {
                    auto add = m_allocator.alloc<NodeBinExprAdd>();
                    add->lhs = expr_lhs2;
                    add->rhs = *expr_rhs;
                    expr->var = add;
                    break;
                }
                case TokenType::star: {
                    auto multi = m_allocator.alloc<NodeBinExprMulti>();
                    multi->lhs = expr_lhs2;
                    multi->rhs = *expr_rhs;
                    expr->var = multi;
                    break;
                }
                case TokenType::sub: {
                    auto sub = m_allocator.alloc<NodeBinExprSub>();
                    sub->lhs = expr_lhs2;
                    sub->rhs = *expr_rhs;
                    expr->var = sub;
                    break;
                }
                case TokenType::div: {
                    auto div = m_allocator.alloc<NodeBinExprDiv>();
                    div->lhs = expr_lhs2;
                    div->rhs = *expr_rhs;
                    expr->var = div;
                    break;
                }
                default:
                    add_error("Unexpected binary operator");
                    return {};
            }

            expr_lhs->var = expr;
        }

        return expr_lhs;
    }

    optional<NodeTerm*> parse_term() {
        if (auto int_lit = try_consume(TokenType::int_lit)) {
            auto term_int_lit = m_allocator.alloc<NodeTermIntLit>();
            term_int_lit->int_lit = *int_lit;
            auto term = m_allocator.alloc<NodeTerm>();
            term->var = term_int_lit;
            return term;
        }

        if (auto ident = try_consume(TokenType::ident)) {
            auto term_ident = m_allocator.alloc<NodeTermIdent>();
            term_ident->ident = *ident;
            auto term = m_allocator.alloc<NodeTerm>();
            term->var = term_ident;
            return term;
        }

        if (try_consume(TokenType::open_paren)) {
            auto expr = parse_expr();
            if (!expr.has_value()) {
                add_error("Expected expression after '('");
                return {};
            }

            if (!expect(TokenType::close_paren, "Expected ')' after expression")) {
                return {};
            }

            auto term_paren = m_allocator.alloc<NodeTermParen>();
            term_paren->expr = *expr;
            auto term = m_allocator.alloc<NodeTerm>();
            term->var = term_paren;
            return term;
        }

        add_error("Expected integer literal, identifier, or parenthesized expression");
        return {};
    }

    // Utility functions
    [[nodiscard]] optional<Token> peek(int offset = 0) const {
        if (m_index + offset >= m_tokens.size()) {
            return {};
        }
        return m_tokens[m_index + offset];
    }

    bool peek_is(TokenType type, int offset = 0) const {
        auto tok = peek(offset);
        return tok && tok->type == type;
    }

    Token consume() {
        if (m_index >= m_tokens.size()) {
            add_error("Unexpected end of input");
            return Token{TokenType::semi, {}}; // Return dummy token
        }
        return m_tokens[m_index++];
    }

    optional<Token> try_consume(TokenType type) {
        if (peek_is(type)) {
            return consume();
        }
        return {};
    }

    bool expect(TokenType type, const string& err) {
        if (auto tok = try_consume(type)) {
            return true;
        }
        add_error(err);
        return false;
    }

    // Member variables
    const vector<Token> m_tokens;
    size_t m_index = 0;
    ArenaAllocator m_allocator;
    
    // Error handling
    vector<ParseError> m_errors;
    vector<size_t> m_line_positions;
    vector<size_t> m_token_lines;
    vector<size_t> m_token_columns;
};