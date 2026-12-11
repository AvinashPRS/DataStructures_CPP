// ================================================================================================================
// ----------------------------------------------------------------------------------------------------------------
//                                              MEAN SHIFT
// ----------------------------------------------------------------------------------------------------------------
// ================================================================================================================
// The Python version only prepares the titanic data and calls an empty CustomMS class.
// This is a complete flat-kernel mean shift:
//   - every point starts as a candidate centroid
//   - each centroid repeatedly moves to the mean of all points within `bandwidth` of it
//   - converged centroids closer than bandwidth/2 are merged
// It is run on the titanic data (non-numeric columns mapped to integer ids, missing values -> 0,
// features standardized, "survived" excluded) and prints the survival rate of every cluster.
//
// Usage: ./mean_shift [path/to/titanic.csv]

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

using namespace std;

using Point = vector<double>;

double dist(const Point& a, const Point& b) {
    double s = 0;
    for (size_t i = 0; i < a.size(); ++i) s += (a[i] - b[i]) * (a[i] - b[i]);
    return sqrt(s);
}

class CustomMS {
public:
    double bandwidth;
    int maxIterations;
    vector<Point> centroids;

    explicit CustomMS(double bandwidth = 0, int maxIterations = 300)
        : bandwidth(bandwidth), maxIterations(maxIterations) {}

    // like sklearn.estimate_bandwidth: mean distance to the k-th nearest neighbour, k = 30% of n
    static double estimateBandwidth(const vector<Point>& data, double quantile = 0.3) {
        size_t n = data.size(), k = max<size_t>(1, size_t(n * quantile));
        double total = 0;
        vector<double> d(n);
        for (size_t i = 0; i < n; ++i) {
            for (size_t j = 0; j < n; ++j) d[j] = dist(data[i], data[j]);
            nth_element(d.begin(), d.begin() + k, d.end());
            total += d[k];
        }
        return total / n;
    }

    void fit(const vector<Point>& data) {
        if (bandwidth <= 0) bandwidth = estimateBandwidth(data);

        vector<Point> shifted;
        for (Point c : data) {
            for (int it = 0; it < maxIterations; ++it) {
                Point mean(c.size(), 0.0);
                int cnt = 0;
                for (const auto& p : data) {
                    if (dist(p, c) <= bandwidth) {
                        for (size_t d = 0; d < p.size(); ++d) mean[d] += p[d];
                        ++cnt;
                    }
                }
                for (auto& v : mean) v /= cnt;
                bool converged = dist(mean, c) < 1e-3 * bandwidth;
                c = mean;
                if (converged) break;
            }
            shifted.push_back(c);
        }

        // merge near-duplicate centroids
        centroids.clear();
        for (const auto& c : shifted) {
            bool dup = false;
            for (const auto& u : centroids)
                if (dist(c, u) < bandwidth / 2) {
                    dup = true;
                    break;
                }
            if (!dup) centroids.push_back(c);
        }
    }

    int predict(const Point& p) const {
        int best = 0;
        for (size_t i = 1; i < centroids.size(); ++i)
            if (dist(p, centroids[i]) < dist(p, centroids[best])) best = i;
        return best;
    }
};

int main(int argc, char* argv[]) {
    string path = argc > 1 ? argv[1] : "../python/data/titanic.csv";
    ifstream in(path);
    if (!in) {
        cerr << "Cannot open " << path << "\n";
        return 1;
    }

    string line;
    getline(in, line);
    if (!line.empty() && line.back() == '\r') line.pop_back();
    vector<string> header;
    {
        stringstream ss(line);
        string h;
        while (getline(ss, h, ',')) header.push_back(h);
    }
    int survivedCol = find(header.begin(), header.end(), "survived") - header.begin();

    vector<vector<string>> raw;
    while (getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        vector<string> row;
        stringstream ss(line);
        string cell;
        while (getline(ss, cell, ',')) row.push_back(cell);
        row.resize(header.size());  // trailing empty cells
        raw.push_back(row);
    }

    // handle non-numerical data: a column that is not fully numeric gets an integer id per unique string
    size_t nCols = header.size();
    vector<vector<double>> table(raw.size(), vector<double>(nCols, 0.0));
    for (size_t c = 0; c < nCols; ++c) {
        bool numeric = true;
        for (auto& r : raw) {
            if (r[c].empty()) continue;  // fillna(0)
            try {
                size_t pos;
                stod(r[c], &pos);
                if (pos != r[c].size()) numeric = false;
            } catch (...) {
                numeric = false;
            }
            if (!numeric) break;
        }
        map<string, int> textDigitVals;
        for (size_t i = 0; i < raw.size(); ++i) {
            const string& v = raw[i][c];
            if (numeric) {
                table[i][c] = v.empty() ? 0.0 : stod(v);
            } else {
                auto it = textDigitVals.emplace(v, (int)textDigitVals.size()).first;
                table[i][c] = it->second;
            }
        }
    }

    // X = all columns except survived, standardized (preprocessing.scale)
    vector<Point> X;
    vector<int> y;
    for (auto& r : table) {
        Point p;
        for (size_t c = 0; c < nCols; ++c)
            if ((int)c != survivedCol) p.push_back(r[c]);
        X.push_back(p);
        y.push_back(int(r[survivedCol]));
    }
    for (size_t d = 0; d < X[0].size(); ++d) {
        double mean = 0, var = 0;
        for (auto& p : X) mean += p[d];
        mean /= X.size();
        for (auto& p : X) var += pow(p[d] - mean, 2);
        double sd = sqrt(var / X.size());
        for (auto& p : X) p[d] = sd == 0 ? 0 : (p[d] - mean) / sd;
    }

    CustomMS ms;
    ms.fit(X);
    cout << "Bandwidth: " << ms.bandwidth << "\n";
    cout << "Number of clusters: " << ms.centroids.size() << "\n\n";

    map<int, pair<int, int>> stats;  // cluster -> (members, survivors)
    for (size_t i = 0; i < X.size(); ++i) {
        auto& s = stats[ms.predict(X[i])];
        s.first++;
        s.second += y[i];
    }
    cout << fixed << setprecision(3);
    for (auto& [c, s] : stats)
        cout << "Cluster " << c << ": " << s.first << " passengers, survival rate " << double(s.second) / s.first
             << "\n";
    return 0;
}
