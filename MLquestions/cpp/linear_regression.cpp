// ================================================================================================================
// ----------------------------------------------------------------------------------------------------------------
//                                      SIMPLE LINEAR REGRESSION
// ----------------------------------------------------------------------------------------------------------------
// ================================================================================================================
// Least squares fit y = slope * x + intercept, plus the coefficient of determination (R^2).
//
// The Python version downloads TSLA prices from Quandl (x = days since first date, y = adjusted close).
// There is no Quandl client in C++, so the data comes from a CSV file of "x,y" rows instead
// (a header row is skipped automatically). Without a file a small built-in sample is used.
//
// Usage: ./linear_regression [path/to/xy.csv]
//        then enter the x values to predict on stdin, e.g.  "10 20 30"

#include <cmath>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

using namespace std;

class CustomLinearRegression {
public:
    double intercept = 0;
    double slope = 0;

    // arithmetic mean
    static double am(const vector<double>& arr) {
        double tot = 0.0;
        for (double v : arr) tot += v;
        return tot / arr.size();
    }

    // slope = (mean(x)*mean(y) - mean(x*y)) / (mean(x)^2 - mean(x^2))
    double bestFit(const vector<double>& x, const vector<double>& y) {
        vector<double> xy(x.size()), xx(x.size());
        for (size_t i = 0; i < x.size(); ++i) {
            xy[i] = x[i] * y[i];
            xx[i] = x[i] * x[i];
        }
        slope = (am(x) * am(y) - am(xy)) / (pow(am(x), 2) - am(xx));
        return slope;
    }

    double yIntercept(const vector<double>& x, const vector<double>& y) {
        intercept = am(y) - slope * am(x);
        return intercept;
    }

    vector<double> predict(const vector<double>& ip) const {
        vector<double> predicted;
        for (double p : ip) predicted.push_back(slope * p + intercept);
        return predicted;
    }

    static double squaredError(const vector<double>& original, const vector<double>& model) {
        double s = 0;
        for (size_t i = 0; i < original.size(); ++i) s += pow(model[i] - original[i], 2);
        return s;
    }

    // R^2 = 1 - SE(model) / SE(mean line)
    static double cod(const vector<double>& original, const vector<double>& model) {
        vector<double> amLine(original.size(), am(original));
        return 1 - squaredError(original, model) / squaredError(original, amLine);
    }
};

int main(int argc, char* argv[]) {
    vector<double> x, y;
    if (argc > 1) {
        ifstream in(argv[1]);
        if (!in) {
            cerr << "Cannot open " << argv[1] << "\n";
            return 1;
        }
        string line;
        while (getline(in, line)) {
            stringstream ss(line);
            string a, b;
            if (!getline(ss, a, ',') || !getline(ss, b, ',')) continue;
            try {
                double xv = stod(a), yv = stod(b);
                x.push_back(xv);
                y.push_back(yv);
            } catch (...) {
                // header or malformed row
            }
        }
    } else {
        x = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
        y = {2.1, 4.3, 5.9, 8.2, 9.8, 12.1, 14.2, 15.8, 18.1, 20.2};
    }

    CustomLinearRegression lr;
    // Always in the order: first slope, then intercept
    double slope = lr.bestFit(x, y);
    double intercept = lr.yIntercept(x, y);
    cout << "Slope: " << slope << "  Intercept: " << intercept << "\n";

    cout << "Enter x to predict y: \n";
    vector<double> ip;
    string line;
    if (getline(cin, line)) {
        stringstream ss(line);
        double v;
        while (ss >> v) ip.push_back(v);
    }

    vector<double> predicted = lr.predict(ip);
    cout << "Predicted value(s) after linear regression : [";
    for (size_t i = 0; i < predicted.size(); ++i) cout << (i ? ", " : "") << predicted[i];
    cout << "]\n";

    vector<double> reg = lr.predict(x);
    cout << "R^2 Value: " << CustomLinearRegression::cod(y, reg) << "\n";
    return 0;
}
