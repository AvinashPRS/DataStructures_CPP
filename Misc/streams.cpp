#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

using namespace std;

/*
C++ provides three main input stream classes—std::istream (std::cin) 
for console input, std::ifstream for file input, and std::istringstream
for in-memory string parsing—all sh

Because all three classes inherit from std::istream, you can write a
single reusable function that reads from any input source.

*/

// Polymorphic helper: works with std::cin, std::ifstream, and std::istringstream
void processStream(std::istream& in, const std::string& sourceName) {
    std::cout << "--- Reading from " << sourceName << " ---\n";
    
    int id;
    std::string name;
    double score;

    // Extract formatted tokens separated by whitespace
    while (in >> id >> name >> score) {
        std::cout << "ID: " << id 
                  << " | Name: " << name 
                  << " | Score: " << score << '\n';
    }
    std::cout << '\n';
}


// main code harness:
int main(int argc, char** argv) {
    // 1. String Input Stream (std::istringstream from <sstream>)
    // Great for parsing lines, CSVs, or unit testing input logic
    std::string rawData = "101 Alice 95.5\n"
                          "102 Bob 88.0\n";
    std::istringstream iss(rawData);
    processStream(iss, "std::istringstream (Memory)");

    // 2. File Input Stream (std::ifstream from <fstream>)
    // Create a temporary sample file first so the demo is self-contained
    {
        std::ofstream outFile("robots.txt");
        outFile << "201 Charlie 91.2\n"
                << "202 Diana 99.8\n";
    }

    std::ifstream inFile("robots.txt");
    if (inFile.is_open()) {
        processStream(inFile, "std::ifstream (File)");
        inFile.close(); // Optional; destructor closes automatically (RAII)
    } else {
        std::cerr << "Failed to open robots.txt\n";
    }

    // 3. Standard Console Input Stream (std::cin from <iostream>)
    // Uncomment the lines below to test interactive keyboard input:
    /*
    std::cout << "Enter records (ID Name Score), press Ctrl+D (Linux/Mac) or Ctrl+Z (Windows) to end:\n";
    processStream(std::cin, "std::cin (Console)");
    */

    // 4. Bonus: Line-by-line reading with std::getline + std::istringstream
    std::istringstream lineSource("301 Eve 84.5\n302 Frank 76.0\n");
    std::string line;
    std::cout << "--- Line-by-Line Hybrid Parsing ---\n";
    while (std::getline(lineSource, line)) {
        std::istringstream lineParser(line);
        int id;
        std::string name;
        double score;
        if (lineParser >> id >> name >> score) {
            std::cout << "Parsed line -> " << name << ": " << score << '\n';
        }
    }

    return 0;
}


/*

#include <iostream>
#include <sstream>
#include <string>

// main code harness:
int main(int argc, char** argv) {
    // 1. Reading full lines with spaces from std::cin
    std::string fullName;
    std::cout << "Enter your full name: ";
    if (std::getline(std::cin, fullName)) {
        std::cout << "Hello, " << fullName << "!\n\n";
    }

    // 2. Using a custom delimiter (e.g., splitting CSV fields by ',')
    std::istringstream csvStream("101,AlphaBot,98.5, Active");
    std::string field;

    std::cout << "CSV Fields:\n";
    while (std::getline(csvStream, field, ',')) {
        std::cout << "- " << field << '\n';
    }

    return 0;
}


*/