#include <iostream>
#include <vector>

using namespace std;

class Solution {
public:
    // Computes the number of islands without modifying the input grid
    int numIslands(const vector<vector<char>>& grid) {
        if (grid.empty() || grid[0].empty()) return 0;

        int rows = grid.size();
        int cols = grid[0].size();
        vector<vector<bool>> visited(rows, vector<bool>(cols, false));
        int islands = 0;
        // Iterate through each cell in the grid:
        for (int row = 0; row < rows; row++) {
            for (int col = 0; col < cols; col++) {
                if (grid[row][col] == '1' && !visited[row][col]) {
                    islands++;
                    dfs(row, col, grid, visited);
                }
            }
        }
        return islands;
    }

private:
    // Direction vectors for moving up, down, left, and right
    const int dRow[4] = {-1, 1, 0, 0};
    const int dCol[4] = {0, 0, -1, 1};

    void dfs(int row, int col, const vector<vector<char>>& grid, vector<vector<bool>>& visited) {
        if (!isValid(row, col, grid, visited)) return;

        visited[row][col] = true;

        for (int i = 0; i < 4; i++) {
            dfs(row + dRow[i], col + dCol[i], grid, visited);
        }
    }

    bool isValid(int row, int col, const vector<vector<char>>& grid, const vector<vector<bool>>& visited) const {
        if (row < 0 || row >= static_cast<int>(grid.size())) return false;
        if (col < 0 || col >= static_cast<int>(grid[0].size())) return false;
        if (visited[row][col]) return false;

        return grid[row][col] == '1';
    }
};

// Helper function to avoid repeating grid-printing logic in main()
void printGrid(const vector<vector<char>>& grid) {
    for (const auto& row : grid) {
        for (char c : row) {
            cout << c << " ";
        }
        cout << '\n';
    }
}


// main code harness:
int main(int argc, char** argv) {
    vector<vector<char>> grid = {
        {'1', '1', '0', '0', '0'},
        {'1', '1', '0', '0', '0'},
        {'0', '0', '1', '0', '0'},
        {'0', '0', '0', '1', '1'}
    };

    cout << "Original Grid:\n";
    printGrid(grid);

    Solution sol;
    int answer = sol.numIslands(grid);
    cout << "\nNumber of Islands = " << answer << '\n';

    cout << "\nGrid After DFS:\n";
    printGrid(grid);

    return 0;
}
