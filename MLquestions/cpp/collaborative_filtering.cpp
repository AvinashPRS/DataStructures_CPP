// ================================================================================================================
// ----------------------------------------------------------------------------------------------------------------
//                                  ITEM-BASED COLLABORATIVE FILTERING
// ----------------------------------------------------------------------------------------------------------------
// ================================================================================================================
// Adjusted cosine similarity between items, then a weighted prediction of a user's rating
// for every item they have not rated yet. Items predicted >= 3.5 are recommended.

#include <cmath>
#include <iostream>
#include <map>
#include <string>
#include <vector>

using namespace std;

using Ratings = map<string, double>;
using UserRatings = map<string, Ratings>;
using SimilarityMatrix = map<string, map<string, double>>;

const double MAX_RATING = 5;
const double MIN_RATING = 1;

UserRatings userData = {
    {"Manish", {{"Interstellar", 4}, {"The Dark Knight", 5}, {"Wanted", 3}, {"Sucker Punch", 2},
                {"Inception", 5}, {"The Conjuring", 3}, {"21 Jump Street", 4}, {"The Prestige", 5}}},
    {"Madhu", {{"Interstellar", 5}, {"The Dark Knight", 5}, {"Wanted", 1}, {"Devil", 3},
               {"The Conjuring", 1}, {"21 Jump Street", 4}, {"Men in Black", 2}}},
    {"Mansukh", {{"Hot Tub Time Machine", 1}, {"Inception", 5}, {"Revenant", 3}, {"Avengers 1", 4},
                 {"Iron Man 2", 3}, {"Batman v Superman", 5}, {"Wanted", 4}}},
    {"Imran", {{"Inception", 5}}},
    {"Kumar", {{"Hot Tub Time Machine", 1}, {"Avengers 1", 4}, {"Avengers 2", 3}, {"The Departed", 5},
               {"Interstellar", 4}, {"Fight Club", 5}, {"Vampires Suck", 1}, {"Twilight", 1}}},
    {"Tori", {{"Notebook", 5}, {"The Terminal", 4}, {"Twilight", 5}, {"Inception", 2},
              {"The Dark Knight", 1}, {"Hot Tub Time Machine", 2}, {"The Vow", 4}}},
    {"Jatin", {{"Inception", 5}, {"The Conjuring", 4}}},
    {"Latha", {{"Twilight", 1}}},
};

const vector<string> itemNames = {
    "Interstellar", "The Dark Knight", "Wanted", "Sucker Punch", "Inception", "The Conjuring",
    "21 Jump Street", "The Prestige", "Devil", "Men in Black", "Hot Tub Time Machine", "Revenant",
    "Avengers 1", "Iron Man 2", "Batman v Superman", "Avengers 2", "The Departed", "Fight Club",
    "Vampires Suck", "Twilight", "Notebook", "The Terminal", "The Vow", "Focus"};

double computeSimilarity(const string& item1, const string& item2, const UserRatings& userRatings) {
    map<string, double> averages;
    for (const auto& [user, ratings] : userRatings) {
        double sum = 0;
        for (const auto& [item, r] : ratings) sum += r;
        averages[user] = sum / ratings.size();
    }

    double num = 0, dem1 = 0, dem2 = 0;
    for (const auto& [user, ratings] : userRatings) {
        auto it1 = ratings.find(item1);
        auto it2 = ratings.find(item2);
        if (it1 != ratings.end() && it2 != ratings.end()) {
            double avg = averages[user];
            num += (it1->second - avg) * (it2->second - avg);
            dem1 += pow(it1->second - avg, 2);
            dem2 += pow(it2->second - avg, 2);
        }
    }
    if (dem1 * dem2 == 0) return 0;
    return num / sqrt(dem1 * dem2);
}

SimilarityMatrix buildSimilarityMatrix(const UserRatings& userRatings) {
    SimilarityMatrix sm;
    for (const auto& a : itemNames) {
        for (const auto& b : itemNames) {
            if (a != b) sm[a][b] = computeSimilarity(a, b, userRatings);
        }
    }
    return sm;
}

// map rating from [MIN, MAX] to [-1, 1]
double normalize(double rating) {
    return (2 * (rating - MIN_RATING) - (MAX_RATING - MIN_RATING)) / (MAX_RATING - MIN_RATING);
}

double denormalize(double rating) {
    return ((rating + 1) * (MAX_RATING - MIN_RATING)) / 2 + MIN_RATING;
}

double prediction(const SimilarityMatrix& sm, const string& username, const string& item) {
    double num = 0, den = 0;
    const auto& simRow = sm.at(item);
    for (const auto& [band, rating] : userData.at(username)) {
        double s = simRow.at(band);
        num += s * normalize(rating);
        den += fabs(s);
    }
    if (den == 0) return 0;
    return denormalize(num / den);
}

vector<string> recommendation(const SimilarityMatrix& sm, const string& username, const UserRatings& userRatings) {
    vector<string> recommend;
    const auto& rated = userRatings.at(username);
    for (const auto& item : itemNames) {
        if (!rated.count(item) && prediction(sm, username, item) >= 3.5) recommend.push_back(item);
    }
    return recommend;
}

void printList(const vector<string>& v) {
    cout << "[";
    for (size_t i = 0; i < v.size(); ++i) cout << (i ? ", " : "") << "'" << v[i] << "'";
    cout << "]\n";
}

int main() {
    SimilarityMatrix sm = buildSimilarityMatrix(userData);

    cout << "Recommendation for Jatin: \n";
    printList(recommendation(sm, "Jatin", userData));

    cout << "Recommendation for Latha: \n";
    printList(recommendation(sm, "Latha", userData));
    return 0;
}
