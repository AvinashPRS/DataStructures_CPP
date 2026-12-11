#include <iostream>
#include <queue>
#include <vector>

class Robot {
public:
    int id;
    double x;
    double y;

    Robot(int id, double x, double y) : id(id), x(x), y(y) {}
};

// main code harness:
int main(int argc, char** argv) {
    std::vector<Robot> robots = {
        {101, 2.0, 3.0},
        {102, 5.0, 4.0},
        {103, 9.0, 6.0},
        {104, 4.0, 7.0},
        {105, 1.0, 1.0}
    };

    // Dynamic query point captured by the lambda
    double refX = 3.0;
    double refY = 3.0;
    int k = 3;

    // Helper to compute squared distance on the fly
    auto distSq = [&](const Robot* r) {
        double dx = r->x - refX;
        double dy = r->y - refY;
        return dx * dx + dy * dy;
    };

    // Max-Heap comparator capturing 'distSq' (and refX, refY)
    auto maxCmp = [&](const Robot* a, const Robot* b) {
        double da = distSq(a);
        double db = distSq(b);
        if (da != db) {
            return da < db; // '<' puts the largest distance at the top
        }
        return a->id > b->id;
    };

    // Store Robot* pointers to avoid copying objects
    std::priority_queue<Robot*, std::vector<Robot*>, decltype(maxCmp)> maxHeap(maxCmp);

    for (Robot& r : robots) {
        maxHeap.push(&r);
        if (maxHeap.size() > static_cast<size_t>(k)) {
            maxHeap.pop(); // Evicts the farthest robot
        }
    }

    std::cout << "K=" << k << " nearest robots (printed farthest to closest):\n";
    while (!maxHeap.empty()) {
        const Robot* top = maxHeap.top();
        std::cout << "ID: " << top->id << " at (" << top->x << ", " << top->y << ")\n";
        maxHeap.pop();
    }

    return 0;
}
