// ================================================================================================================
// ----------------------------------------------------------------------------------------------------------------
//                                              DBSCAN
// ----------------------------------------------------------------------------------------------------------------
// ================================================================================================================
// Density based clustering of the concentric circles dataset.
// The data is standardized (zero mean, unit variance) before clustering.
// Instead of plotting, the program prints the label of each point and a per-cluster summary.
//
// Usage: ./dbscan [path/to/concentric_circles.csv]

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <map>
#include <queue>
#include <sstream>
#include <string>
#include <vector>

using namespace std;

using Point = vector<double>;

class CustomDBSCAN {
public:
    static constexpr int CORE = -1;
    static constexpr int BORDER = -2;
    // label 0 = outlier (noise)

    // Find all neighbour points at epsilon distance (Euclidean)
    vector<int> neighbourPoints(const vector<Point>& data, int pointId, double epsilon) const {
        vector<int> points;
        for (int i = 0; i < (int)data.size(); ++i) {
            double d = 0;
            for (size_t k = 0; k < data[i].size(); ++k) d += pow(data[i][k] - data[pointId][k], 2);
            if (sqrt(d) <= epsilon) points.push_back(i);
        }
        return points;
    }

    // Returns {labels, number of clusters + 1}; cluster ids start at 1
    pair<vector<int>, int> fit(const vector<Point>& data, double eps, int minPt) const {
        int n = data.size();
        vector<int> pointLabel(n, 0);
        vector<vector<int>> pointCount(n);
        vector<bool> isCore(n, false);
        vector<int> border;

        for (int i = 0; i < n; ++i) pointCount[i] = neighbourPoints(data, i, eps);

        // Find all the core points, border points and outliers
        for (int i = 0; i < n; ++i) {
            if ((int)pointCount[i].size() >= minPt) {
                pointLabel[i] = CORE;
                isCore[i] = true;
            } else {
                border.push_back(i);
            }
        }
        for (int i : border) {
            for (int j : pointCount[i]) {
                if (isCore[j]) {
                    pointLabel[i] = BORDER;
                    break;
                }
            }
        }

        // BFS from each unassigned core point to collect its density-reachable points
        int cluster = 1;
        for (int i = 0; i < n; ++i) {
            if (pointLabel[i] != CORE) continue;
            queue<int> q;
            pointLabel[i] = cluster;
            for (int x : pointCount[i]) {
                if (pointLabel[x] == CORE) {
                    q.push(x);
                    pointLabel[x] = cluster;
                } else if (pointLabel[x] == BORDER) {
                    pointLabel[x] = cluster;
                }
            }
            while (!q.empty()) {
                int cur = q.front();
                q.pop();
                for (int y : pointCount[cur]) {
                    if (pointLabel[y] == CORE) {
                        pointLabel[y] = cluster;
                        q.push(y);
                    }
                    if (pointLabel[y] == BORDER) pointLabel[y] = cluster;
                }
            }
            ++cluster;
        }
        return {pointLabel, cluster};
    }

    void summarize(const vector<int>& labels, int numberOfClusters) const {
        map<int, int> counts;
        for (int l : labels) counts[l]++;
        for (int c = 0; c < numberOfClusters; ++c) {
            cout << (c == 0 ? "Outliers" : "Cluster " + to_string(c)) << ": " << counts[c] << " points\n";
        }
    }
};

vector<Point> readCsv(const string& path) {
    ifstream in(path);
    if (!in) {
        cerr << "Cannot open " << path << "\n";
        exit(1);
    }
    vector<Point> data;
    string line;
    while (getline(in, line)) {
        if (line.empty()) continue;
        stringstream ss(line);
        string cell;
        Point p;
        try {
            while (getline(ss, cell, ',')) p.push_back(stod(cell));
        } catch (...) {
            continue;  // header row
        }
        data.push_back(p);
    }
    return data;
}

// StandardScaler equivalent
void standardize(vector<Point>& data) {
    size_t dims = data[0].size(), n = data.size();
    for (size_t k = 0; k < dims; ++k) {
        double mean = 0, var = 0;
        for (auto& p : data) mean += p[k];
        mean /= n;
        for (auto& p : data) var += pow(p[k] - mean, 2);
        double sd = sqrt(var / n);
        for (auto& p : data) p[k] = sd == 0 ? 0 : (p[k] - mean) / sd;
    }
}

int main(int argc, char* argv[]) {
    string path = argc > 1 ? argv[1] : "../python/data/concentric_circles.csv";
    vector<Point> X = readCsv(path);
    standardize(X);

    CustomDBSCAN dbscan;
    auto [labels, clusters] = dbscan.fit(X, 0.25, 4);

    cout << "[";
    for (size_t i = 0; i < labels.size(); ++i) cout << (i ? ", " : "") << labels[i];
    cout << "] " << clusters << "\n\n";

    dbscan.summarize(labels, clusters);
    return 0;
}
