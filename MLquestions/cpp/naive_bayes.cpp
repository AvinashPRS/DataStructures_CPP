// ================================================================================================================
// ----------------------------------------------------------------------------------------------------------------
//                                              NAIVE BAYES
// ----------------------------------------------------------------------------------------------------------------
// ================================================================================================================
// Multinomial Naive Bayes classifying emails as spam / not spam.
// Tokens are lower-cased; tokens without any letter (numbers, punctuation) are dropped
// (the Python version uses nltk.word_tokenize for this; here a small tokenizer does the same job).
// Word likelihoods use additive smoothing with alpha = 0.5 and scores are summed in log space.

#include <cctype>
#include <cmath>
#include <iostream>
#include <map>
#include <set>
#include <string>
#include <vector>

using namespace std;

using Tokens = vector<string>;

// split on whitespace and punctuation (apostrophes stay inside words), keep tokens with a letter
Tokens tokenize(const string& text) {
    Tokens tokens;
    string cur;
    auto flush = [&] {
        bool hasAlpha = false;
        for (char c : cur) hasAlpha |= isalpha((unsigned char)c) != 0;
        if (hasAlpha) tokens.push_back(cur);
        cur.clear();
    };
    for (char ch : text) {
        unsigned char c = ch;
        if (isalnum(c) || c == '\'') cur += char(tolower(c));
        else flush();
    }
    flush();
    return tokens;
}

class CustomNB {
    static constexpr double ALPHA = 0.5;
    // label -> word -> count
    map<string, map<string, int>> wordCounts;
    map<string, int> totalWords;
    map<string, int> docCounts;
    set<string> vocabulary;
    int totalDocs = 0;

public:
    void train(const vector<Tokens>& texts, const vector<string>& labels) {
        for (size_t i = 0; i < texts.size(); ++i) {
            const string& label = labels[i];
            docCounts[label]++;
            totalDocs++;
            for (const auto& w : texts[i]) {
                wordCounts[label][w]++;
                totalWords[label]++;
                vocabulary.insert(w);
            }
        }
    }

    // log P(label) + sum over words of log P(word | label)
    map<string, double> scores(const Tokens& text) const {
        map<string, double> s;
        double V = vocabulary.size();
        for (const auto& [label, docs] : docCounts) {
            double logp = log(double(docs) / totalDocs);
            const auto& wc = wordCounts.count(label) ? wordCounts.at(label) : map<string, int>{};
            double total = totalWords.count(label) ? totalWords.at(label) : 0;
            for (const auto& w : text) {
                auto it = wc.find(w);
                double c = it == wc.end() ? 0 : it->second;
                logp += log((c + ALPHA) / (total + ALPHA * V));
            }
            s[label] = logp;
        }
        return s;
    }

    string predict(const Tokens& text) const {
        auto s = scores(text);
        string best;
        double bestScore = -INFINITY;
        for (auto& [label, v] : s)
            if (v > bestScore) {
                bestScore = v;
                best = label;
            }
        return best;
    }
};

int main() {
    // "0" means spam, "1" means not spam
    map<string, vector<string>> emails = {
        {"0",
         {"Dear friend, win 1000$ cash right now!!.", " Webcams Day & Night - All LIVE - Webcams Contest",
          "Congratulations, you've won a free car!"}},
        {"1",
         {"Hey, Can you redo the presentation and send it on by Friday?",
          "Thank you for the documents, I will revert as soon as possible", "Open the Pod bay doors, HAL.",
          " I'm sorry, Dave. I'm afraid I can't do that."}}};

    vector<Tokens> t;
    vector<string> labl;
    for (auto& [k, mails] : emails)
        for (auto& mail : mails) {
            t.push_back(tokenize(mail));
            labl.push_back(k);
        }

    CustomNB nb;
    nb.train(t, labl);

    vector<string> inputs = {"Open the Pod bay doors, HAL.", "Webcams Day & Night - All LIVE - Webcams Contest",
                             "Hey, Can you redo the presentation and send it on by Friday?",
                             "Win a free car right now!"};
    for (auto& ip : inputs) {
        Tokens tokens = tokenize(ip);
        auto s = nb.scores(tokens);
        cout << "\"" << ip << "\"\n  log P(spam) = " << s["0"] << ", log P(not spam) = " << s["1"] << "  -> "
             << (nb.predict(tokens) == "0" ? "spam" : "not spam") << "\n";
    }
    return 0;
}
