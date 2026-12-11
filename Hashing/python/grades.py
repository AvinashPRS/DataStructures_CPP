"""
Accelerated C++ style grading program (map of letter grade -> students).

Reads records from stdin in the form:
    name midterm final hw1 hw2 hw3 ...
(one student per line), computes the final grade, then groups the students
by letter grade using a dict (ordered by key, like std::map).

Example:
    printf "Alice 90 95 100 90 98\\nBob 70 60 75 80\\n" | python3 grades.py
"""
import sys
from dataclasses import dataclass


def median(vec):
    """Compute the median of a list of numbers (copies its argument)."""
    if not vec:
        raise ValueError("median of an empty vector")
    vec = sorted(vec)
    mid = len(vec) // 2
    return (vec[mid] + vec[mid - 1]) / 2 if len(vec) % 2 == 0 else vec[mid]


def grade(midterm, final, homework):
    """
    Overall grade from midterm, final and homework.
    `homework` can be a single number or a list of homework grades.
    """
    if isinstance(homework, (list, tuple)):
        if not homework:
            raise ValueError("student has done no homework")
        homework = median(homework)
    return 0.2 * midterm + 0.4 * final + 0.4 * homework


@dataclass
class StudentInfo:
    name: str
    final_grade: float


def read(line):
    """Parse one record line into a StudentInfo, or return None if the line is empty."""
    tokens = line.split()
    if len(tokens) < 3:
        return None
    name = tokens[0]
    midterm, final = float(tokens[1]), float(tokens[2])
    homework = [float(x) for x in tokens[3:]]
    return StudentInfo(name, grade(midterm, final, homework))


# main code harness:
def main():
    students = []                              # list of StudentInfo records
    for line in sys.stdin:
        record = read(line)
        if record is not None:
            students.append(record)

    # alphabetize the records
    students.sort(key=lambda s: s.name)        # note: this is a stable sort, so the original order is preserved for students with the same name

    # assign letter grades
    grades = {}
    for s in students:
        if s.final_grade > 90:
            letter = "A"
        elif s.final_grade > 80:
            letter = "B"
        elif s.final_grade > 70:
            letter = "C"
        elif s.final_grade > 60:
            letter = "D"
        else:
            letter = "F"
        grades.setdefault(letter, []).append(s)

    for letter in sorted(grades):
        article = "an " if letter in ("A", "F") else "a "
        names = ", ".join(s.name for s in grades[letter])
        print(f"The student(s) who got {article}{letter} are: {names}")


if __name__ == "__main__":
    main()



"""
# How is sorted used in the list:
In the provided code, the `sorted` function is used in two different contexts:
1. **Sorting the list of students by name**:
```python
students.sort(key=lambda s: s.name)



sorted() returns a new sorted list from any iterable. It leaves the original unchanged.

nums = [3, 1, 4, 1, 5]
result = sorted(nums)
print(result)  # [1, 1, 3, 4, 5]
print(nums)    # [3, 1, 4, 1, 5]  (unchanged)

Optional arguments:

- reverse=True sorts in descending order:
sorted(nums, reverse=True)  # [5, 4, 3, 1, 1]
- key=func sorts by whatever the function returns for each item:
words = ["banana", "Apple", "cherry"]
sorted(words, key=len)        # ['Apple', 'banana', 'cherry']
sorted(words, key=str.lower)  # ignores case: ['Apple', 'banana', 'cherry']

people = [("Bob", 30), ("Al", 25)]
sorted(people, key=lambda p: p[1])  # sort by age: [('Al', 25), ('Bob', 30)]

sorted() vs list.sort():

┌───────────────────────┬───────────────────────────────────────────────┬────────────────────────┐
│                       │                   sorted(x)                   │        x.sort()        │
├───────────────────────┼───────────────────────────────────────────────┼────────────────────────┤
│ Returns               │ a new list                                    │ None                   │
├───────────────────────┼───────────────────────────────────────────────┼────────────────────────┤
│ Changes the original? │ No                                            │ Yes, sorts it in place │
├───────────────────────┼───────────────────────────────────────────────┼────────────────────────┤
│ Works on              │ any iterable (list, tuple, string, dict, set) │ lists only             │
└───────────────────────┴───────────────────────────────────────────────┴────────────────────────┘

A common mistake is writing x = x.sort(), which sets x to None. Use either x.sort() on its own line or x = sorted(x).

Other things to know:
- The sort is stable: items that compare equal stay in their original order.
- On a dict, sorted(d) returns the sorted keys.
- On a string, sorted("cab") returns ['a', 'b', 'c'].


# sorting using lambda functions:
A lambda function is an anonymous function defined with the `lambda` keyword. It can take any
number of arguments but can only have one expression. The syntax is:
```python
lambda arguments: expression
```
class Student:
    def __init__(self, name, grade):
        self.name = name
        self.grade = grade

students = [Student("Charlie", 85), Student("Alice", 92), Student("Bob", 78)]

# Sorts the list in-place by name
students.sort(key=lambda s: s.name)

print([s.name for s in students])
# Output: ['Alice', 'Bob', 'Charlie']


class Student:
    def __init__(self, name, grade):
        self.name = name
        self.grade = grade

students = [Student("Charlie", 85), Student("Alice", 92), Student("Bob", 78)]

# Sorts in-place from lowest grade to highest grade
students.sort(key=lambda s: s.grade)

print([(s.name, s.grade) for s in students])
# Output: [('Bob', 78), ('Charlie', 85), ('Alice', 92)]



# Sorts in-place from highest grade to lowest grade
students.sort(key=lambda s: s.grade, reverse=True)

print([(s.name, s.grade) for s in students])
# Output: [('Alice', 92), ('Charlie', 85), ('Bob', 78)]



When a student's grades attribute is a list (like [85, 92, 78]), you need two separate sorting steps.

class Student:
    def __init__(self, name, grades):
        self.name = name
        self.grades = grades

students = [
    Student("Charlie", [85, 92, 78]),
    Student("Alice", [95, 88, 91]),
    Student("Bob", [72, 95, 80])
]

# Step 1: Sort each student's individual grade list in-place (highest to lowest)
for s in students:
    s.grades.sort(reverse=True)

# Step 2: Sort the students by their newly sorted grade lists (highest first)
students.sort(key=lambda s: s.grades, reverse=True)

for s in students:
    print(f"{s.name}: {s.grades}")

# Output:
# Alice: [95, 91, 88]
# Bob: [95, 80, 72]
# Charlie: [92, 85, 78]











"""