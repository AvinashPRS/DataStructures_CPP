"""
Word counting with maps (Accelerated C++ style).

Reads words from stdin, counts each word, then groups words by their count
and prints them in increasing order of count (like std::map, keys sorted).

Example:
    echo "a b a c b a" | python3 maps.py
"""
import sys
from collections import Counter

# main code harness:
def main():
    # store each word and an associated counter
    counters = Counter(sys.stdin.read().split())

    # group words by how often they occur
    occurrences = {}
    for word in sorted(counters):
        occurrences.setdefault(counters[word], []).append(word)     # setdefault() returns the value for the key if it is in the dictionary; if not, it inserts the key with a value of default and returns default. Here, we are using an empty list as the default value.

    for count in sorted(occurrences):
        print(f"words that occur {count} time(s): " + ", ".join(occurrences[count]))


if __name__ == "__main__":
    main()




"""

If counters = {"apple": 2, "banana": 1, "cherry": 2}, running this line in a loop over counters produces:
python
occurrences = {
    2: ["apple", "cherry"],
    1: ["banana"]
}


"""