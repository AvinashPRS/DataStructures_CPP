#include <iostream>
#include <vector>
#include <limits>

// main code harness:
int main(int argc, char** argv)
{
    std::vector<double> nums = {5.6, 8.1, 2.3, 10.4, -1.2, 7.8};

    double minimum = std::numeric_limits<double>::max();

    for (double x : nums)
    {
        if (x < minimum)
            minimum = x;
    }

    std::cout << "Minimum = " << minimum << std::endl;

    return 0;
}



/*
#include <iostream>
#include <limits>

int main() {
    // Integer bounds
    std::cout << "int min:    " << std::numeric_limits<int>::min() << '\n';
    std::cout << "int max:    " << std::numeric_limits<int>::max() << '\n';
    std::cout << "uint64 max: " << std::numeric_limits<unsigned long long>::max() << '\n';

    // Floating-point bounds (Crucial distinction!)
    // min() returns the smallest POSITIVE normalized value (closest to zero)
    // lowest() returns the most NEGATIVE finite value
    std::cout << "double min (smallest positive): " << std::numeric_limits<double>::min() << '\n';
    std::cout << "double lowest (most negative):   " << std::numeric_limits<double>::lowest() << '\n';
    std::cout << "double max:                      " << std::numeric_limits<double>::max() << '\n';

    // Precision and type traits
    std::cout << "int is_signed:    " << std::boolalpha << std::numeric_limits<int>::is_signed << '\n';
    std::cout << "double digits10:  " << std::numeric_limits<double>::digits10 << '\n'; // Safe decimal digits

    return 0;
}


# parctical use cases:

#include <algorithm>
#include <iostream>
#include <limits>
#include <vector>

int main() {
    std::vector<double> temps = {-12.5, -3.2, -45.0, -8.1};

    double highest = std::numeric_limits<double>::lowest();
    double lowest  = std::numeric_limits<double>::max();

    for (double t : temps) {
        highest = std::max(highest, t);
        lowest  = std::min(lowest, t);
    }

    std::cout << "Range: " << lowest << " to " << highest << '\n';
    return 0;
}


//std::numeric_limits<std::streamsize>::max() is the standard idiomatic
//way to tell std::cin.ignore() to discard everything up to the next newline.

#include <iostream>
#include <limits>

int main() {
    int age;
    std::cout << "Enter age: ";
    if (!(std::cin >> age)) {
        std::cin.clear(); // Reset error flags
        // Ignore all characters until '\n'
        std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
        std::cout << "Invalid input cleared.\n";
    }
    return 0;
}



*/