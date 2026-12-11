#include <iostream>
#include <queue>
#include <vector>

/*
To create a max-heap or min-heap of custom class objects in C++
using decltype, pass a custom lambda comparator inside decltype(...)
as the third template argument to std::priority_queue, and pass the
lambda instance itself to the constructor

By default, std::priority_queue places the element considered
"largest" at the top. A comparator returning true means the first
argument (a) has lower priority than the second (b) and goes lower
in the heap.


Key Syntax Rules

• Three Template Arguments. std::priority_queue requires all three template parameters (Type, Container, Comparator) whenever you provide a custom comparator. You must explicitly include std::vector<Robot> as the second parameter.
• Constructor Argument (C++11/14/17). In C++17 and earlier, lambdas have no default constructor. You must pass maxCmp inside the parentheses maxHeap(maxCmp) in addition to decltype(maxCmp) inside the angle brackets.
• C++20 Simplification. If you compile with C++20 or newer, stateless lambdas are default-constructible. You can omit the constructor argument and write std::priority_queue<Robot, std::vector<Robot>, decltype(maxCmp)> maxHeap;.
• Comparison Direction. Use < inside your lambda to build a max-heap, and use > to build a min-heap.

If you'd like to adapt this further, let me know:
• Whether your lambda needs to capture local variables (like a dynamic query point (ref_x, ref_y))
• If you are storing pointers (Robot* or std::shared_ptr<Robot>) instead of copying objects by value


*/

class Robot {
public:
    int id;
    double distSq;

    Robot(int id, double distSq) : id(id), distSq(distSq) {}
};


// main code harness:
int main(int argc, char** argv) {
    // 1. Max-Heap: Largest distSq stays at the top
    // Returns true if 'a' is smaller than 'b' (so 'b' floats to the top)
    auto maxCmp = [](const Robot& a, const Robot& b) {
        if (a.distSq != b.distSq) {
            return a.distSq < b.distSq;
        }
        return a.id > b.id; // Tie-breaker: smaller ID has higher priority
    };

    std::priority_queue<Robot, std::vector<Robot>, decltype(maxCmp)> maxHeap(maxCmp);

    // 2. Min-Heap: Smallest distSq stays at the top
    // Returns true if 'a' is larger than 'b' (so 'b' floats to the top)
    auto minCmp = [](const Robot& a, const Robot& b) {
        if (a.distSq != b.distSq) {
            return a.distSq > b.distSq;
        }
        return a.id > b.id; // Tie-breaker: smaller ID has higher priority
    };

    std::priority_queue<Robot, std::vector<Robot>, decltype(minCmp)> minHeap(minCmp);

    // Populate both heaps
    std::vector<Robot> robots = {
        {101, 13.0},
        {102, 5.0},
        {103, 25.0},
        {104, 5.0}
    };

    for (const auto& r : robots) {
        maxHeap.push(r);
        minHeap.push(r);
    }

    std::cout << "Max-Heap (Farthest first):\n";
    while (!maxHeap.empty()) {
        std::cout << "ID: " << maxHeap.top().id << " | distSq: " << maxHeap.top().distSq << '\n';
        maxHeap.pop();
    }

    std::cout << "\nMin-Heap (Closest first):\n";
    while (!minHeap.empty()) {
        std::cout << "ID: " << minHeap.top().id << " | distSq: " << minHeap.top().distSq << '\n';
        minHeap.pop();
    }

    return 0;
}

