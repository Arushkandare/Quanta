#pragma once
#include <iostream>
#include <string>
#include <vector>
#include <optional>
#include <cctype>
using namespace std;

enum class TokenType {
    exit,
    int_lit,
    semi,
    open_paren,
    close_paren,
    ident,
    let,
    eq,
    plus,
    star,
    sub,
    div,
    open_curly,
    close_curly,
    if_,
    elif,
    else_,
};

optional<int> bin_pred(TokenType type) {
    switch (type) {
        case TokenType::plus:
        case TokenType::sub:
            return 0;
        case TokenType::div:    
        case TokenType::star:
            return 1;
        default:
            return {};
    }
}

struct Token {
    TokenType type;
    optional<string> value;
};

class Tokenizer {
public:
    explicit Tokenizer(string src)
        : m_src(move(src)) {}

    vector<Token> tokenize() {
        vector<Token> tokens;
        string buf;
        
        while (peek().has_value()) {
            if (isalpha(peek().value())) {
                buf.push_back(consume());
                while (peek().has_value() && isalnum(peek().value())) {
                    buf.push_back(consume());
                }
                
                // Handle keywords
                if (buf == "exit") {
                    tokens.push_back({TokenType::exit});
                } else if (buf == "let") {
                    tokens.push_back({TokenType::let});
                } else if (buf == "if") {
                    tokens.push_back({TokenType::if_});
                } else if (buf == "elif") {
                    tokens.push_back({TokenType::elif});
                } else if (buf == "else") {
                    tokens.push_back({TokenType::else_});
                } else {
                    tokens.push_back({TokenType::ident, buf});
                }
                buf.clear();
                
            } else if (isdigit(peek().value())) {
                buf.push_back(consume());
                while (peek().has_value() && isdigit(peek().value())) {
                    buf.push_back(consume());
                }
                tokens.push_back({TokenType::int_lit, buf});
                buf.clear();
                
            } else if (peek().value() == '/' && peek(1).has_value() && peek(1).value() == '/') {
                // Handle single-line comments
                consume();
                consume();
                while (peek().has_value() && peek().value() != '\n') {
                    consume();
                }
                
            } else if (peek().value() == '/' && peek(1).has_value() && peek(1).value() == '*') {
                // Handle multi-line comments
                consume();
                consume();
                while (peek().has_value()) {
                    if (peek().value() == '*' && peek(1).has_value() && peek(1).value() == '/') {
                        consume(); // consume '*'
                        consume(); // consume '/'
                        break;
                    }
                    consume();
                }
                
            } else if (peek().value() == '(') {
                consume();
                tokens.push_back({TokenType::open_paren});
            } else if (peek().value() == ')') {
                consume();
                tokens.push_back({TokenType::close_paren});
            } else if (peek().value() == '=') {
                consume();
                tokens.push_back({TokenType::eq});
            } else if (peek().value() == '+') {
                consume();
                tokens.push_back({TokenType::plus});
            } else if (peek().value() == '*') {
                consume();
                tokens.push_back({TokenType::star});
            } else if (peek().value() == '-') {
                consume();
                tokens.push_back({TokenType::sub});
            } else if (peek().value() == '/') {
                consume();
                tokens.push_back({TokenType::div});
            } else if (peek().value() == '{') {
                consume();
                tokens.push_back({TokenType::open_curly});
            } else if (peek().value() == '}') {
                consume();
                tokens.push_back({TokenType::close_curly});
            } else if (peek().value() == ';') {
                consume();
                tokens.push_back({TokenType::semi});
            } else if (isspace(peek().value())) {
                consume();
            } else {
                cerr << "Unexpected character: '" << peek().value() << "'" << endl;
                exit(EXIT_FAILURE);
            }
        }

        m_index = 0;
        return tokens;
    }

private:
    [[nodiscard]] optional<char> peek(int offset = 0) const {
        if (m_index + offset >= m_src.length()) {
            return {};
        } else {
            return m_src.at(m_index + offset);
        }   
    }

    inline char consume() {
        return m_src.at(m_index++);
    }

    const string m_src;
    size_t m_index = 0;
};