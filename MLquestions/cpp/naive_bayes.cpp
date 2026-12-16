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

/*
• Removed the flush lambda and inner loop: Tracking hasAlpha as each character is added removes the extra pass over cur when a word ends.
• Direct unsigned char range-for loop: Iterating as for (unsigned char c : text) safely handles <cctype> functions (isalnum, isalpha, tolower) without needing a separate cast line inside the loop.
• Added std::move: Moving cur into tokens prevents unnecessary string allocations/copies. Note that cur.clear() is still called right after std::move(cur) to guarantee cur is empty and ready for the next token.
• Added std:: prefixes: Explicitly scoping standard library types and functions avoids reliance on using namespace std; in headers or larger files.
*/


/*
This code trains a Multinomial Naive Bayes classifier to label emails as spam ("0") or not spam ("1"). It learns from word counts. When a new email arrives, 
it scores the email under both labels and picks the label with the higher score.

1. train() builds the count tables
main() builds two parallel vectors. t[i] contains the tokens for email i, and labl[i] contains its label.
Field	What it stores	Example from the training data
==========================================================================================================
docCounts	Number of emails per label	3 spam and 4 not spam
wordCounts	Number of times each word occurs under each label	"""webcams"" appears twice in spam"
totalWords	Total token occurrences per label	19 tokens across the 3 spam emails
vocabulary	Unique words across both labels	"""webcams"" occupies one entry"
totalDocs	Total number of training emails	7

The difference between wordCounts and vocabulary matters. Repeating "webcams" increases its count, while the set still stores it only once.

2. scores() calculates how well each label fits
Each label starts with its prior probability, estimated from the training emails. Here, spam starts at \(3/7\), and not spam starts at \(4/7\).

For every token in the input, the code calculates a smoothed word likelihood. With \(V\) unique words in the training vocabulary:
\[
P(w\mid \text{label}) =
\frac{\text{count of }w\text{ under the label} + 0.5}
{\text{total tokens under the label} + 0.5V}
\]
The 0.5 is additive smoothing. For example, "webcams" gets a numerator of 2.5 under spam and 0.5 under not spam.
Smoothing gives a word a positive likelihood even when its count for that label is zero.

The classifier adds the log of each likelihood to the log prior:
\[
\operatorname{score}(\text{label}) =
\log P(\text{label}) +
\sum_{w\text{ in email}} \log P(w\mid\text{label})
\]
The naive assumption is that token occurrences are independent once the label is given. The multinomial model counts each occurrence,
so a word appearing twice contributes twice. Adding logs is equivalent to multiplying probabilities and avoids numerical underflow from multiplying many small numbers.

3. predict() picks the higher score
For "Win a free car right now!", the words "win", "free", "car", "right", and "now" all appeared in the spam training emails. Their combined evidence outweighs the
slightly higher prior for not spam, so the classifier predicts spam.

One detail about the printed output. The fields labeled log P(spam) and log P(not spam) are unnormalized log scores. They’re sufficient for ranking the labels.
To read them as probabilities for a particular email, you would normalize the two scores with softmax.


*/



// split on whitespace and punctuation (apostrophes stay inside words), keep tokens with a letter
Tokens tokenize(const std::string& text) {
    Tokens tokens;
    std::string cur;
    bool hasAlpha = false;

    for (unsigned char c : text) {
        if (std::isalnum(c) || c == '\'') {
            hasAlpha |= std::isalpha(c) != 0;
            cur += static_cast<char>(std::tolower(c));
        } else {
            if (hasAlpha) tokens.push_back(std::move(cur));
            cur.clear();
            hasAlpha = false;
        }
    }
    if (hasAlpha) tokens.push_back(std::move(cur));
    return tokens;
}


// Multinomial Naive Bayes classifier
class CustomNB {
    static constexpr double ALPHA = 0.5;
    // label -> word -> count
    map<string, map<string, int>> wordCounts; // Nested map: For each label (spam/not spam), it maps words to their counts.
    map<string, int> totalWords;              // Total number of words for each label (spam/not spam)
    map<string, int> docCounts;               // Number of documents (emails) for each label (spam/not spam)
    set<string> vocabulary;                   // Unique words across all labels, used for smoothing
    int totalDocs = 0;                        // Total number of documents (emails) across all labels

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


    // predict the label with the highest score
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


// main code harness:
int main(int argc, char** argv) {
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
