// ================================================================================================================
// ----------------------------------------------------------------------------------------------------------------
//                                                  A STAR
// ----------------------------------------------------------------------------------------------------------------
// ================================================================================================================
// A* path finding on a character grid read from a file:
//   'S' start, 'E' end, '#' wall, anything else is walkable.
// Heuristic = Manhattan distance (return 0 from heuristic() to get Dijkstra's algorithm).
// Output map: route '*', nodes still in the open list 'O', visited (closed) nodes 'C'.
//
// Usage: ./a_star [path/to/graph.in]

#include <cstdlib>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <queue>
#include <string>
#include <tuple>
#include <vector>

using namespace std;

using Pos = pair<int, int>;

// each Node in the Graph
class Node {
    char key;                 // display char; also used to check presence in the open list ('O')
    double priority = 0.0;    // priority with which it is inserted to the open list
    int distFromStart = 0;    // distance travelled till this node
    vector<Node*> neighbors;
    Node* parent = nullptr;   // node from which this was visited
    bool traversable = false;
    Pos pos;

public:
    Node(char key, int i, int j) : key(key), pos(i, j) {}

    void addNeighbor(Node* n) { neighbors.push_back(n); }
    void setTraversability(bool t) { traversable = t; }
    bool isTraversable() const { return traversable; }
    char getKey() const { return key; }
    void setKey(char k) { key = k; }
    Pos getPos() const { return pos; }
    void setPriority(double p) { priority = p; }
    double getPriority() const { return priority; }
    void setParent(Node* p) { parent = p; }
    Node* getParent() const { return parent; }
    int getDistFromStart() const { return distFromStart; }
    void setDistFromStart(int d) { distFromStart = d; }
    const vector<Node*>& getNeighbors() const { return neighbors; }
};

class Graph {
    map<Pos, unique_ptr<Node>> nodes;

public:
    void addNode(unique_ptr<Node> node) {
        Pos p = node->getPos();
        nodes[p] = move(node);
    }

    Node* getNode(Pos pos) const {
        auto it = nodes.find(pos);
        return it == nodes.end() ? nullptr : it->second.get();
    }

    // Add an edge from node1 to node2
    void addEdge(Node* node1, Node* node2) { node1->addNeighbor(node2); }
};

class Map2D {
    Graph graph;
    Node* startNode = nullptr;
    Node* endNode = nullptr;
    int rows = 0, cols = 0;

    bool isValid(int i, int j) const {
        Node* n = graph.getNode({i, j});
        return n && n->isTraversable();
    }

public:
    explicit Map2D(const string& filePath) {
        ifstream in(filePath);
        if (!in) {
            cerr << "Cannot open " << filePath << "\n";
            exit(1);
        }
        vector<string> lines;
        string line;
        while (getline(in, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            lines.push_back(line);
        }
        rows = lines.size();
        cols = rows ? lines[0].size() : 0;

        // each character is a node; '#' is not traversable
        for (int i = 0; i < rows; ++i) {
            for (int j = 0; j < (int)lines[i].size(); ++j) {
                char ch = lines[i][j];
                auto node = make_unique<Node>(ch, i, j);
                node->setTraversability(ch != '#');
                if (ch == 'S') startNode = node.get();
                else if (ch == 'E') endNode = node.get();
                graph.addNode(move(node));
            }
        }
        if (!startNode || !endNode) {
            cerr << "No start or no end in map\n";
            exit(1);
        }

        // for each node, add an edge to every traversable 4-neighbour
        const int di[] = {1, -1, 0, 0}, dj[] = {0, 0, 1, -1};
        for (int i = 0; i < rows; ++i)
            for (int j = 0; j < cols; ++j) {
                Node* cur = graph.getNode({i, j});
                if (!cur) continue;
                for (int d = 0; d < 4; ++d)
                    if (isValid(i + di[d], j + dj[d])) graph.addEdge(cur, graph.getNode({i + di[d], j + dj[d]}));
            }
    }

    void printMap() const {
        for (int i = 0; i < rows; ++i) {
            for (int j = 0; j < cols; ++j) {
                Node* n = graph.getNode({i, j});
                cout << (n ? n->getKey() : ' ');
            }
            cout << "\n";
        }
    }

    Node* getStart() const { return startNode; }
    Node* getEnd() const { return endNode; }
};

class AStar {
    // (priority, insertion order, node): min-heap; insertion order breaks ties deterministically
    using Entry = tuple<double, long, Node*>;
    priority_queue<Entry, vector<Entry>, greater<Entry>> openList;
    long counter = 0;
    Map2D& m;
    map<Pos, bool> closedList;  // visited nodes

    // manhattan distance; returning 0 turns this into Dijkstra's algorithm
    static double heuristic(const Node* a, const Node* b) {
        auto [i1, j1] = a->getPos();
        auto [i2, j2] = b->getPos();
        return abs(i1 - i2) + abs(j1 - j2);
    }

public:
    explicit AStar(Map2D& inMap) : m(inMap) {
        Node* start = m.getStart();
        start->setDistFromStart(0);
        start->setPriority(heuristic(start, m.getEnd()));
        start->setParent(nullptr);
        openList.push({start->getPriority(), counter++, start});
    }

    void findPath() {
        while (true) {
            // empty open list implies no route
            if (openList.empty()) {
                cout << "No route!\n";
                return;
            }

            Node* current = get<2>(openList.top());
            openList.pop();

            // reached the end: follow parents back to the start
            if (current == m.getEnd()) {
                while (current != m.getStart()) {
                    current->setKey('*');
                    current = current->getParent();
                }
                current->setKey('*');
                return;
            }

            // unweighted graph adds 1; otherwise use the edge weight
            int newLevel = current->getDistFromStart() + 1;

            for (Node* nb : current->getNeighbors()) {
                if (closedList.count(nb->getPos())) continue;  // already visited
                // already in the open list with a path that is no longer
                if (nb->getKey() == 'O' && newLevel >= nb->getDistFromStart()) continue;

                nb->setKey('O');
                nb->setParent(current);
                nb->setDistFromStart(newLevel);
                nb->setPriority(nb->getDistFromStart() + heuristic(nb, m.getEnd()));
                openList.push({nb->getPriority(), counter++, nb});
            }
            closedList[current->getPos()] = true;
            current->setKey('C');

            // un-comment to watch the algorithm step by step
            // m.printMap(); cin.get();
        }
    }

    Map2D& getMap() { return m; }
};

int main(int argc, char* argv[]) {
    string path = argc > 1 ? argv[1] : "../python/data/graph.in";
    Map2D inpMap(path);
    cout << "Initial Map:\n";
    inpMap.printMap();

    AStar aStar(inpMap);
    aStar.findPath();
    cout << "Map with route(*), unvisited nodes(-/O/#), visited nodes(C)\n";
    aStar.getMap().printMap();
    return 0;
}
