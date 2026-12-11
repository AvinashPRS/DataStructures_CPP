# Machine-Learning-Algorithms-from-Scratch (C++)

C++17 versions of the programs in `../python`. They use only the standard library (no numpy, pandas,
sklearn or matplotlib), so plots are replaced by printed results.

## Build & run

Run from this folder: the default data paths point at `../python/data/`. Each program also takes the data file path as its first argument.

```sh
g++ -std=c++17 -O2 -pthread a_star.cpp -o a_star
./a_star                      # or ./a_star path/to/graph.in
```

`-pthread` is needed for `k_nearest_neighbours_parallel.cpp` and `random_forest_classifier.cpp`.

## Files

| C++ | Python | Notes |
|-----|--------|-------|
| `a_star.cpp` | `a-star.py` | |
| `collaborative_filtering.cpp` | `Collaborative Filtering.py` | |
| `dbscan.cpp` | `DBSCAN.py` | Prints labels and per-cluster counts instead of a plot |
| `decision_trees.cpp` | `Decision Trees.py` | Uses `titanic-subset.csv` (`data/test.csv` does not exist); entropy counting bug fixed |
| `fp_growth.cpp` | `FP Growth.py` | Python is an empty class; this is a full FP-Growth on a sample basket |
| `genetic_algorithm.cpp` | `Genetic Algorithm.py` | |
| `k_means_clustering.cpp` | `K Means Clustering.py` | Prints centroids and clusters instead of a plot |
| `k_nearest_neighbours.cpp` | `K Nearest Neighbours.py` | |
| `k_nearest_neighbours_parallel.cpp` | `K Nearest Neighbours - In Parallel.py` | `std::thread` pool of 8 instead of `multiprocessing` |
| `linear_regression.cpp` | `Linear Regression.py` | Reads `x,y` from a CSV (or built-in sample) instead of Quandl |
| `logistic_regression.cpp` | `Logistic Regression.py` | Python does not run; this implements the intended regularized gradient descent |
| `mean_shift.cpp` | `Mean Shift.py` | Python is a stub; full flat-kernel mean shift on `titanic.csv` |
| `naive_bayes.cpp` | `Naive Bayes.py` | Simple tokenizer instead of nltk; log-space multinomial NB |
| `random_forest_classifier.cpp` | `random forest classifier.py` | From-scratch forest on `chronic_kidney_disease.csv` (Python loads a remote CSV) |
| `support_vector_machine.cpp` | `Support Vector Machine.py` | |
