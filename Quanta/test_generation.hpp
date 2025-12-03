#pragma once

#include <sstream>
#include <map>
#include <iostream>
#include <cassert>
#include <algorithm>
#include <variant>
#include <stdexcept>
#include "./parser.hpp"

using namespace std;

// Error handling for code generation
struct GenerationError {
    string message;
    string context;
};

class Generator {
public:
    explicit Generator(NodeProg prog)
        : m_prog(std::move(prog)) {}

    string gen_prog() {
        try {
            m_output << "global _start\n_start:\n";

            for (const NodeStmt& stmt : m_prog.stmts) {
                if (!gen_stmt(stmt)) {
                    return "";
                }
            }

            m_output << "    mov rax, 60\n";
            m_output << "    mov rdi, 0\n";
            m_output << "    syscall\n";

            return m_output.str();
        } catch (const exception& e) {
            add_error("Program generation failed", e.what());
            return "";
        }
    }

    const vector<GenerationError>& get_errors() const {
        return m_errors;
    }

    bool has_errors() const {
        return !m_errors.empty();
    }

private:
    void add_error(const string& message, const string& context = "") {
        m_errors.push_back({message, context});
        cerr << "Generation error: " << message;
        if (!context.empty()) {
            cerr << " (" << context << ")";
        }
        cerr << endl;
    }

    bool gen_term(const NodeTerm* term) {
        if (!term) {
            add_error("Null term pointer");
            return false;
        }

        struct TermVisitor {
            Generator& gen;
            bool success = true;

            void operator()(const NodeTermIntLit* lit) {
                if (!lit) {
                    gen.add_error("Null integer literal");
                    success = false;
                    return;
                }
                if (!lit->int_lit.value.has_value()) {
                    gen.add_error("Integer literal has no value");
                    success = false;
                    return;
                }
                gen.m_output << "    mov rax, " << lit->int_lit.value.value() << "\n";
                gen.push("rax");
            }

            void operator()(const NodeTermIdent* ident) {
                if (!ident) {
                    gen.add_error("Null identifier");
                    success = false;
                    return;
                }
                if (!ident->ident.value.has_value()) {
                    gen.add_error("Identifier has no value");
                    success = false;
                    return;
                }

                const string& name = ident->ident.value.value();
                auto it = find_if(gen.m_vars.cbegin(), gen.m_vars.cend(), 
                    [&](const Var& var) { return var.name == name; });

                if (it == gen.m_vars.cend()) {
                    gen.add_error("Undeclared identifier: " + name);
                    success = false;
                    return;
                }

                stringstream offset;
                offset << "QWORD [rsp + " << (gen.m_stack_size - it->stack_loc - 1) * 8 << "]";
                gen.push(offset.str());
            }

            void operator()(const NodeTermParen* term_paren) {
                if (!term_paren) {
                    gen.add_error("Null parenthesized term");
                    success = false;
                    return;
                }
                if (!term_paren->expr) {
                    gen.add_error("Parenthesized term has null expression");
                    success = false;
                    return;
                }
                success = gen.gen_expr(term_paren->expr);
            }
        };

        try {
            TermVisitor visitor{*this};
            visit(visitor, term->var);
            return visitor.success;
        } catch (const exception& e) {
            add_error("Exception in term generation", e.what());
            return false;
        }
    }

    bool gen_bin_expr(const NodeBinExpr* bin_expr) {
        if (!bin_expr) {
            add_error("Null binary expression pointer");
            return false;
        }

        struct BinExprVisitor {
            Generator& gen;
            bool success = true;

            void operator()(const NodeBinExprAdd* add) {
                if (!add) {
                    gen.add_error("Null addition expression");
                    success = false;
                    return;
                }
                if (!add->lhs || !add->rhs) {
                    gen.add_error("Addition expression has null operands");
                    success = false;
                    return;
                }
                success = gen.gen_expr(add->lhs) && gen.gen_expr(add->rhs);
                if (success) {
                    gen.pop("rbx");
                    gen.pop("rax");
                    gen.m_output << "    add rax, rbx\n";
                    gen.push("rax");
                }
            }

            void operator()(const NodeBinExprSub* sub) {
                if (!sub) {
                    gen.add_error("Null subtraction expression");
                    success = false;
                    return;
                }
                if (!sub->lhs || !sub->rhs) {
                    gen.add_error("Subtraction expression has null operands");
                    success = false;
                    return;
                }
                success = gen.gen_expr(sub->lhs) && gen.gen_expr(sub->rhs);
                if (success) {
                    gen.pop("rbx");
                    gen.pop("rax");
                    gen.m_output << "    sub rax, rbx\n";
                    gen.push("rax");
                }
            }

            void operator()(const NodeBinExprMulti* multi) {
                if (!multi) {
                    gen.add_error("Null multiplication expression");
                    success = false;
                    return;
                }
                if (!multi->lhs || !multi->rhs) {
                    gen.add_error("Multiplication expression has null operands");
                    success = false;
                    return;
                }
                success = gen.gen_expr(multi->lhs) && gen.gen_expr(multi->rhs);
                if (success) {
                    gen.pop("rbx");
                    gen.pop("rax");
                    gen.m_output << "    mul rbx\n";
                    gen.push("rax");
                }
            }

            void operator()(const NodeBinExprDiv* div) {
                if (!div) {
                    gen.add_error("Null division expression");
                    success = false;
                    return;
                }
                if (!div->lhs || !div->rhs) {
                    gen.add_error("Division expression has null operands");
                    success = false;
                    return;
                }
                success = gen.gen_expr(div->lhs) && gen.gen_expr(div->rhs);
                if (success) {
                    gen.pop("rbx");
                    gen.pop("rax");
                    gen.m_output << "    xor rdx, rdx\n";
                    gen.m_output << "    div rbx\n";
                    gen.push("rax");
                }
            }
        };

        try {
            BinExprVisitor visitor{*this};
            visit(visitor, bin_expr->var);
            return visitor.success;
        } catch (const exception& e) {
            add_error("Exception in binary expression generation", e.what());
            return false;
        }
    }

    bool gen_expr(const NodeExpr* expr) {
        if (!expr) {
            add_error("Null expression pointer");
            return false;
        }

        struct ExprVisitor {
            Generator& gen;
            bool success = true;

            void operator()(const NodeTerm* term) {
                success = gen.gen_term(term);
            }

            void operator()(const NodeBinExpr* bin_expr) {
                success = gen.gen_bin_expr(bin_expr);
            }
        };

        try {
            ExprVisitor visitor{*this};
            visit(visitor, expr->var);
            return visitor.success;
        } catch (const exception& e) {
            add_error("Exception in expression generation", e.what());
            return false;
        }
    }

    bool gen_scope(const NodeScope* scope) {
        if (!scope) {
            add_error("Null scope pointer");
            return false;
        }

        begin_scope();
        for (const NodeStmt* stmt : scope->stmts) {
            if (!stmt) {
                add_error("Null statement in scope");
                end_scope();
                return false;
            }
            if (!gen_stmt(*stmt)) {
                end_scope();
                return false;
            }
        }
        end_scope();
        return true;
    }

    bool gen_if_pred(const NodeIfPred* pred, const string& end_label) {
        if (!pred) {
            add_error("Null if predicate pointer");
            return false;
        }

        struct PredVisitor {
            Generator& gen;
            const string& end_label;
            bool success = true;

            void operator()(const NodeIfPredElif* elif) {
                if (!elif) {
                    gen.add_error("Null elif predicate");
                    success = false;
                    return;
                }
                if (!elif->expr || !elif->scope) {
                    gen.add_error("Elif predicate has null expression or scope");
                    success = false;
                    return;
                }

                if (!gen.gen_expr(elif->expr)) {
                    success = false;
                    return;
                }
                gen.pop("rax");
                string label = gen.create_label();
                gen.m_output << "    test rax, rax\n";
                gen.m_output << "    jz " << label << "\n";
                
                if (!gen.gen_scope(elif->scope)) {
                    success = false;
                    return;
                }
                
                gen.m_output << "    jmp " << end_label << "\n";
                gen.m_output << label << ":\n";
                
                if (elif->pred.has_value()) {
                    success = gen.gen_if_pred(elif->pred.value(), end_label);
                }
            }

            void operator()(const NodeIfPredElse* else_) {
                if (!else_) {
                    gen.add_error("Null else predicate");
                    success = false;
                    return;
                }
                if (!else_->scope) {
                    gen.add_error("Else predicate has null scope");
                    success = false;
                    return;
                }
                success = gen.gen_scope(else_->scope);
            }
        };

        try {
            PredVisitor visitor{*this, end_label};
            visit(visitor, pred->var);
            return visitor.success;
        } catch (const exception& e) {
            add_error("Exception in if predicate generation", e.what());
            return false;
        }
    }

    bool gen_stmt(const NodeStmt& stmt) {
        struct StmtVisitor {
            Generator& gen;
            bool success = true;

            void operator()(const NodeStmtExit& exit_stmt) {
                if (!exit_stmt.expr) {
                    gen.add_error("Exit statement has null expression");
                    success = false;
                    return;
                }
                success = gen.gen_expr(exit_stmt.expr);
                if (success) {
                    gen.pop("rdi");
                    gen.m_output << "    mov rax, 60\n";
                    gen.m_output << "    syscall\n";
                }
            }

            void operator()(const NodeStmtLet& let_stmt) {
                if (!let_stmt.ident.value.has_value()) {
                    gen.add_error("Let statement has invalid identifier");
                    success = false;
                    return;
                }
                if (!let_stmt.expr) {
                    gen.add_error("Let statement has null expression");
                    success = false;
                    return;
                }

                const string& name = let_stmt.ident.value.value();
                auto it = find_if(gen.m_vars.cbegin(), gen.m_vars.cend(),
                    [&](const Var& var) { return var.name == name; });

                if (it != gen.m_vars.cend()) {
                    gen.add_error("Variable already defined: " + name);
                    success = false;
                    return;
                }

                gen.m_vars.push_back({.name = name, .stack_loc = gen.m_stack_size});
                success = gen.gen_expr(let_stmt.expr);
            }

            void operator()(const NodeStmtAssign& stmt_assign) {
                if (!stmt_assign.ident.value.has_value()) {
                    gen.add_error("Assignment statement has invalid identifier");
                    success = false;
                    return;
                }
                if (!stmt_assign.expr) {
                    gen.add_error("Assignment statement has null expression");
                    success = false;
                    return;
                }

                const string& name = stmt_assign.ident.value.value();
                auto it = find_if(gen.m_vars.begin(), gen.m_vars.end(),
                    [&](const Var& var) { return var.name == name; });

                if (it == gen.m_vars.end()) {
                    gen.add_error("Undeclared identifier: " + name);
                    success = false;
                    return;
                }

                success = gen.gen_expr(stmt_assign.expr);
                if (success) {
                    gen.pop("rax");
                    gen.m_output << "    mov [rsp + " << (gen.m_stack_size - it->stack_loc - 1) * 8 << "], rax\n";
                }
            }

            void operator()(const NodeScope* scope) {
                success = gen.gen_scope(scope);
            }

            void operator()(const NodeStmtIf* stmt_if) {
                if (!stmt_if) {
                    gen.add_error("Null if statement");
                    success = false;
                    return;
                }
                if (!stmt_if->expr || !stmt_if->scope) {
                    gen.add_error("If statement has null expression or scope");
                    success = false;
                    return;
                }

                if (!gen.gen_expr(stmt_if->expr)) {
                    success = false;
                    return;
                }
                
                gen.pop("rax");
                string end_label = gen.create_label();
                gen.m_output << "    test rax, rax\n";
                gen.m_output << "    jz " << end_label << "\n";
                
                if (!gen.gen_scope(stmt_if->scope)) {
                    success = false;
                    return;
                }
                
                if (stmt_if->pred.has_value()) {
                    string skip_label = gen.create_label();
                    gen.m_output << "    jmp " << skip_label << "\n";
                    gen.m_output << end_label << ":\n";
                    success = gen.gen_if_pred(stmt_if->pred.value(), skip_label);
                    gen.m_output << skip_label << ":\n";
                } else {
                    gen.m_output << end_label << ":\n";
                }
            }
        };

        try {
            StmtVisitor visitor{*this};
            visit(visitor, stmt.var);
            return visitor.success;
        } catch (const exception& e) {
            add_error("Exception in statement generation", e.what());
            return false;
        }
    }

    // Utility functions for stack and scope management
    void push(const string& val) {
        m_output << "    push " << val << "\n";
        m_stack_size++;
    }

    void pop(const string& reg) {
        m_output << "    pop " << reg << "\n";
        m_stack_size--;
    }

    void begin_scope() {
        m_scopes.push_back(m_vars.size());
    }

    void end_scope() {
        size_t pop_count = m_vars.size() - m_scopes.back();
        m_output << "    add rsp, " << pop_count * 8 << "\n";
        m_stack_size -= pop_count;
        for (size_t i = 0; i < pop_count; i++) {
            m_vars.pop_back();
        }
        m_scopes.pop_back();
    }

    string create_label() {
        stringstream ss;
        ss << "label" << m_label_count++;
        return ss.str();
    }

    struct Var {
        string name;
        size_t stack_loc;
    };

    const NodeProg m_prog;
    stringstream m_output;
    size_t m_stack_size = 0;
    vector<Var> m_vars{};
    vector<size_t> m_scopes{};
    int m_label_count = 0;
    vector<GenerationError> m_errors;
};