// ================================================================================================================
// ----------------------------------------------------------------------------------------------------------------
//                                          K MEANS CLUSTERING
// ----------------------------------------------------------------------------------------------------------------
// ================================================================================================================
// K means clustering applied to normalized IPL player data (columns "one", "two").
// Instead of a scatter plot, the final centroids and cluster members are printed.
//
// Usage: ./k_means_clustering [path/to/ipl.csv]

#include <cmath>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

using namespace std;

using Point = vector<double>;

double distance(const Point& a, const Point& b) {
    double s = 0;
    for (size_t i = 0; i < a.size(); ++i) s += (a[i] - b[i]) * (a[i] - b[i]);
    return sqrt(s);
}

class KMeans {
public:
    int k;
    double tolerance;
    int maxIterations;
    map<int, Point> centroids;
    map<int, vector<Point>> classes;

    KMeans(int k = 3, double tolerance = 0.0001, int maxIterations = 500)
        : k(k), tolerance(tolerance), maxIterations(maxIterations) {}

    void fit(const vector<Point>& data) {
        // the first 'k' elements in the dataset are the initial centroids
        for (int i = 0; i < k; ++i) centroids[i] = data[i];

        for (int iter = 0; iter < maxIterations; ++iter) {
            classes.clear();
            for (int i = 0; i < k; ++i) classes[i] = {};

            // assign every point to its nearest centroid
            for (const auto& features : data) classes[predict(features)].push_back(features);

            auto previous = centroids;

            // recompute each centroid as the mean of its points
            for (auto& [c, pts] : classes) {
                if (pts.empty()) continue;
                Point avg(pts[0].size(), 0.0);
                for (auto& p : pts)
                    for (size_t d = 0; d < p.size(); ++d) avg[d] += p[d];
                for (auto& v : avg) v /= pts.size();
                centroids[c] = avg;
            }

            // stop when no centroid moved (in percent) more than the tolerance
            bool isOptimal = true;
            for (auto& [c, curr] : centroids) {
                const Point& orig = previous[c];
                double s = 0;
                for (size_t d = 0; d < curr.size(); ++d) s += (curr[d] - orig[d]) / orig[d] * 100.0;
                if (s > tolerance) isOptimal = false;
            }
            if (isOptimal) break;
        }
    }

    int predict(const Point& p) const {
        int best = 0;
        double bestDist = INFINITY;
        for (auto& [c, centroid] : centroids) {
            double d = distance(p, centroid);
            if (d < bestDist) {
                bestDist = d;
                best = c;
            }
        }
        return best;
    }
};

// main code harness:
int main(int argc, char* argv[]) {
    string path = argc > 1 ? argv[1] : "../python/data/ipl.csv";
    ifstream in(path);
    if (!in) {
        cerr << "Cannot open " << path << "\n";
        return 1;
    }
    vector<Point> X;
    string line;
    getline(in, line);  // header: one,two
    while (getline(in, line)) {
        if (line.empty() || line == "\r") continue;
        stringstream ss(line);
        string cell;
        Point p;
        while (getline(ss, cell, ',')) p.push_back(stod(cell));
        X.push_back(p);
    }

    KMeans km(3);
    km.fit(X);

    for (auto& [c, centroid] : km.centroids) {
        cout << "Centroid " << c << ": (" << centroid[0] << ", " << centroid[1] << ")  -> "
             << km.classes[c].size() << " points\n";
    }
    cout << "\n";
    for (auto& [c, pts] : km.classes) {
        cout << "Cluster " << c << ":";
        for (auto& p : pts) cout << " (" << p[0] << ", " << p[1] << ")";
        cout << "\n";
    }
    return 0;
}
