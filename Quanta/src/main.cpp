#include <iostream>
#include <fstream>
#include <sstream>
#include <optional>
#include <vector>
#include <cstdlib>

#include "tokenization.hpp"
#include "parser.hpp"
#include "arena.hpp"      
#include "generation.hpp" 

using namespace std;

int main(int argc, char* argv[]) {
    if (argc != 2) {
        cerr << "Incorrect Usage. Correct Usage is:" << endl;
        cerr << "quanta <input.qt>" << endl;
        return EXIT_FAILURE;
    }

    string filename = argv[1];
    if (filename.size() < 3 || filename.substr(filename.size() - 3) != ".qt") {
        cerr << "Invalid file extension. Please provide a file with .qt extension." << endl;
        return EXIT_FAILURE;
    }

    string contents;
    {
        stringstream contents_stream;
        ifstream input(argv[1]);
        if (!input.is_open()) {
            cerr << "Error: Could not open file " << argv[1] << endl;
            return EXIT_FAILURE;
        }
        contents_stream << input.rdbuf();
        contents = contents_stream.str();
    }

    cout << "Processing file: " << filename << endl;
    cout << "Contents:\n" << contents << endl;

    Tokenizer tokenizer(move(contents));
    vector<Token> tokens = tokenizer.tokenize();

    // Debug: Print tokens
    cout << "Tokens:" << endl;
    for (const auto& token : tokens) {
        cout << "Type: " << static_cast<int>(token.type);
        if (token.value.has_value()) {
            cout << ", Value: " << token.value.value();
        }
        cout << endl;
    }

    Parser parser(move(tokens));
    optional<NodeProg> prog = parser.parse_prog();

    // Check for parser errors
    if (parser.has_errors()) {
        cerr << "Parser errors occurred:" << endl;
        for (const auto& error : parser.get_errors()) {
            cerr << "Line " << error.line << ", Column " << error.column 
                 << ": " << error.message << endl;
        }
        return EXIT_FAILURE;
    }

    if (!prog.has_value()) {
        cerr << "Error: Invalid program - parsing failed" << endl;
        return EXIT_FAILURE;
    }

    cout << "Parsing successful!" << endl;
    
    Generator generator(prog.value());
    {
        ofstream file("out.asm");
        if (!file.is_open()) {
            cerr << "Error: Could not create output file 'out.asm'" << endl;
            return EXIT_FAILURE;
        }
        file << generator.gen_prog();
    }

    cout << "Generated assembly code in 'out.asm'" << endl;

    if (system("nasm -felf64 out.asm") != 0) {
        cerr << "Error: Assembly failed" << endl;
        return EXIT_FAILURE;
    }

    if (system("ld -o out out.o") != 0) {
        cerr << "Error: Linking failed" << endl;
        return EXIT_FAILURE;
    }

    cout << "Successfully compiled to 'out'" << endl;
    
    return EXIT_SUCCESS;
}