// OOP: templates, exceptions, STL containers and algorithms, smart pointers.
#include <algorithm>
#include <iostream>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>
using namespace std;

template <typename T>
class Stack {
public:
    void push(const T &item) { items.push_back(item); }
    T pop() {
        if (items.empty()) throw runtime_error("the stack is empty");
        T last = items.back();
        items.pop_back();
        return last;
    }

private:
    vector<T> items;
};
template <typename T>
T largest(T a, T b) { return a > b ? a : b; }

int main() {
    Stack<string> stack;
    stack.push("bottom");
    stack.push("top");
    try {
        while (true) cout << stack.pop() << endl;
    } catch (const exception &e) {
        cout << "Error: " << e.what() << endl;
    }
    cout << largest(3, 9) << " " << largest(2.5, 1.5) << endl;

    vector<string> words;
    map<string, int> counts;
    string word;
    while (cin >> word) words.push_back(word), counts[word]++;  // until the input ends
    sort(words.begin(), words.end());
    for (const string &w : words) cout << w << " ";
    cout << endl;
    for (const auto &[text, times] : counts) cout << text << ": " << times << endl;

    unique_ptr<int> number = make_unique<int>(5);
    auto twice = [&number] { return *number * 2; };
    cout << twice() << endl;
    return 0;
}
