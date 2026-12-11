// ================================================================================================================
// ----------------------------------------------------------------------------------------------------------------
//                                          GENETIC ALGORITHM
// ----------------------------------------------------------------------------------------------------------------
// ================================================================================================================
// Evolves a server schedule (per day, per rack: [server_id, start_hour, duration]) so that the number
// of servers up in each hour matches the required cron job capacity read from cron_jobs_schedule.csv.
// Cost = 0.5 * over-capacity + 3 * under-capacity.
//
// Usage: ./genetic_algorithm [path/to/cron_jobs_schedule.csv]

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <random>
#include <sstream>
#include <string>
#include <vector>

using namespace std;

const int HOURS = 24;

using Server = array<int, 3>;            // {server_id, start_time, duration}
using DayPlan = vector<Server>;
using Plan = vector<DayPlan>;            // [day][rack]
using Capacity = vector<vector<int>>;    // [day][hour]

mt19937 rng(random_device{}());

// uniform integer in [low, high)  (same semantics as np.random.randint)
int randint(int low, int high) { return uniform_int_distribution<int>(low, high - 1)(rng); }

class CustomGeneticAlgorithm {
public:
    bool serverPresent(const Server& s, int time) const {
        int start = s[1], end = s[1] + s[2];
        return time >= start && time < end;
    }

    // number of servers up in each hour of each day
    Capacity deployedToHourlyPlanning(const Plan& plan) const {
        Capacity week(plan.size(), vector<int>(HOURS, 0));
        for (size_t d = 0; d < plan.size(); ++d)
            for (const auto& server : plan[d])
                for (int t = 0; t < HOURS; ++t) week[d][t] += serverPresent(server, t);
        return week;
    }

    Plan generateRandomPlan(int nDays, int nRacks) const {
        Plan plan(nDays);
        for (auto& day : plan)
            for (int id = 0; id < nRacks; ++id) day.push_back({id, randint(0, 23), randint(0, 12)});
        return plan;
    }

    vector<Plan> generateInitialPopulation(int size, int nDays, int nRacks) const {
        vector<Plan> pop;
        for (int i = 0; i < size; ++i) pop.push_back(generateRandomPlan(nDays, nRacks));
        return pop;
    }

    double calculateFitness(const Capacity& deployed, const Capacity& required) const {
        double over = 0, under = 0;
        for (size_t d = 0; d < deployed.size(); ++d)
            for (int t = 0; t < HOURS; ++t) {
                int dev = deployed[d][t] - required[d][t];
                if (dev > 0) over += dev;
                else under -= dev;
            }
        const double overCost = 0.5, underCost = 3;
        return overCost * over + underCost * under;
    }

    // uniform crossover: every gene comes from dad or mom with probability 1/2
    vector<Plan> crossover(const vector<Plan>& population, int nOffspring) const {
        int n = population.size();
        vector<Plan> offspring;
        for (int k = 0; k < nOffspring; ++k) {
            const Plan& dad = population[randint(0, max(1, n - 1))];
            const Plan& mom = population[randint(0, max(1, n - 1))];
            Plan child = dad;
            for (size_t d = 0; d < child.size(); ++d)
                for (size_t r = 0; r < child[d].size(); ++r)
                    for (int g = 0; g < 3; ++g)
                        if (randint(0, 2) == 0) child[d][r][g] = mom[d][r][g];
            offspring.push_back(child);
        }
        return offspring;
    }

    void mutateParent(Plan& parent, int nMutations) const {
        for (int k = 0; k < nMutations; ++k) {
            int d = randint(0, parent.size());
            int r = randint(0, parent[0].size());
            int g = randint(0, 2);
            parent[d][r][g] = randint(0, 12);
        }
    }

    void mutateGen(vector<Plan>& population, int nMutations) const {
        for (auto& p : population) mutateParent(p, nMutations);
    }

    bool isAcceptable(const Plan& p) const {
        for (auto& day : p)
            for (auto& s : day)
                if (s[2] > 12) return false;
        return true;
    }

    vector<Plan> selectAcceptable(const vector<Plan>& population) const {
        vector<Plan> res;
        for (auto& p : population)
            if (isAcceptable(p)) res.push_back(p);
        return res;
    }

    vector<Plan> selectBest(const vector<Plan>& population, const Capacity& required, int nBest) const {
        vector<pair<double, int>> fitness;
        for (int i = 0; i < (int)population.size(); ++i)
            fitness.push_back({calculateFitness(deployedToHourlyPlanning(population[i]), required), i});
        stable_sort(fitness.begin(), fitness.end());

        cout << "Current generation's optimal schedule has cost: " << fitness[0].first << "\n";

        // keep the selected parents in their original population order (like the Python version)
        vector<int> idx;
        for (int i = 0; i < min(nBest, (int)fitness.size()); ++i) idx.push_back(fitness[i].second);
        sort(idx.begin(), idx.end());
        vector<Plan> selected;
        for (int i : idx) selected.push_back(population[i]);
        return selected;
    }

    vector<Plan> run(const Capacity& required, int nIterations, int populationSize = 500) const {
        auto population = generateInitialPopulation(populationSize, required.size(), 24);
        for (int it = 0; it < nIterations; ++it) {
            population = selectAcceptable(population);
            population = selectBest(population, required, 100);
            population = crossover(population, populationSize);
            mutateGen(population, 1);
        }
        return selectBest(population, required, 1);
    }
};

int main(int argc, char* argv[]) {
    string path = argc > 1 ? argv[1] : "../python/data/cron_jobs_schedule.csv";
    ifstream in(path);
    if (!in) {
        cerr << "Cannot open " << path << "\n";
        return 1;
    }

    // columns: job_id, day, hour, capacity
    Capacity required(5, vector<int>(HOURS, 0));
    string line;
    getline(in, line);  // header
    while (getline(in, line)) {
        if (line.empty() || line == "\r") continue;
        stringstream ss(line);
        string cell;
        vector<int> rec;
        while (getline(ss, cell, ',')) rec.push_back(stoi(cell));
        required[rec[1]][rec[2]] += rec[3];
    }

    CustomGeneticAlgorithm ga;
    auto best = ga.run(required, 100);
    auto schedule = ga.deployedToHourlyPlanning(best[0]);

    cout << "\nOptimal Server Schedule: \n";
    for (auto& day : schedule) {
        for (int v : day) cout << setw(3) << v;
        cout << "\n";
    }
    return 0;
}
