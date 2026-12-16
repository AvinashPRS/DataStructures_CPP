#include <cctype>
#include <fstream>
#include <iostream>
#include <istream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>


// g++ -std=c++17 -O2 tokenize.cpp -o tokenizer && ./tokenizer
// note the following code is used in Naive Bayes spam filter example, but here we focus on the tokenizer itself
// The tokenizer reads from any std::istream (std::cin, std::ifstream, std::istringstream, etc.) and extracts 
// tokens based on alphanumeric characters and apostrophes. It ignores punctuation and whitespace, and converts all tokens to lowercase.
// Only tokens containing at least one alphabetic character are retained.
using Tokens = std::vector<std::string>;         // Type alias for a vector of strings representing tokens

// Core stream tokenizer: works with std::cin, std::ifstream, std::istringstream, etc.
Tokens tokenize(std::istream& in) {
    Tokens tokens;
    std::string cur;
    bool hasAlpha = false;

    // Read each character from the input stream:
    for (std::istreambuf_iterator<char> it(in), end; it != end; ++it) {
        unsigned char c = static_cast<unsigned char>(*it);
        if (std::isalnum(c) || c == '\'') {
            hasAlpha |= std::isalpha(c) != 0;      // Check if the character is alphabetic, hasAlpha |= std::isalpha(c) != 0; acts as a one-way "latch" that sets hasAlpha to true as soon as at least one alphabetic letter is found in the current word, and keeps it true for the rest of that word
            cur += static_cast<char>(std::tolower(c));
        } else {     // Non-alphanumeric character encountered, a delimiter for tokens, we need to finalize the current token if it has at least one alphabetic character
            if (hasAlpha) tokens.push_back(std::move(cur));   // Move the current token into the tokens vector, only if it contains at least one alphabetic character
            cur.clear();             // Clear the current token string for the next token
            hasAlpha = false;        // Reset for the next token
        }
    }
    if (hasAlpha) tokens.push_back(std::move(cur));
    return tokens;
}

// Convenience overload for direct string literals / std::string
Tokens tokenize(const std::string& text) {
    std::istringstream ss(text);
    return tokenize(ss);
}

// Helper function to print tokens cleanly
void printTokens(const std::string& label, const Tokens& tokens) {
    std::cout << label << " (" << tokens.size() << " tokens): [ ";
    for (size_t i = 0; i < tokens.size(); ++i) {
        std::cout << "\"" << tokens[i] << "\"" << (i + 1 < tokens.size() ? ", " : " ");
    }
    std::cout << "]\n\n";
}


// main code harness:
int main(int argc, char* argv[]) {
    // ---------------------------------------------------------
    // USE CASE 1: std::istringstream (In-memory string stream)
    // ---------------------------------------------------------
    std::istringstream iss("Dear friend, win 1000$ cash right now!! It's free.");
    Tokens t1 = tokenize(iss);
    printTokens("1. From std::istringstream", t1);

    // ---------------------------------------------------------
    // USE CASE 2: Direct std::string overload
    // ---------------------------------------------------------
    Tokens t2 = tokenize("Open the Pod bay doors, HAL. 2001!");
    printTokens("2. From std::string overload", t2);

    // ---------------------------------------------------------
    // USE CASE 3: std::ifstream (Reading from a file)
    // ---------------------------------------------------------
    const std::string filename = "sample_email.txt";
    
    // Create a temporary file for demonstration
    {
        std::ofstream outFile(filename);
        outFile << "Subject: Meeting Update\n"
                << "Hey, can you redo the presentation by Friday? Thanks!";
    }

    std::ifstream inFile(filename);
    if (inFile.is_open()) {
        Tokens t3 = tokenize(inFile);
        printTokens("3. From std::ifstream (" + filename + ")", t3);
        inFile.close();
    } else {
        std::cerr << "Error: Could not open " << filename << "\n";
    }

    // ---------------------------------------------------------
    // USE CASE 4: std::cin (Standard Console / Piped Input)
    // ---------------------------------------------------------
    std::cout << "4. Enter text to tokenize (press Ctrl+D on Linux/Mac or Ctrl+Z then Enter on Windows to finish):\n> ";
    Tokens t4 = tokenize(std::cin);
    printTokens("\nResult from std::cin", t4);

    return 0;
}
