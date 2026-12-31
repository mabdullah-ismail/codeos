// PF: writing, appending to and reading a text file.
#include <fstream>
#include <iostream>
#include <string>
using namespace std;

int main() {
    ofstream out("marks.txt");
    if (!out) {
        cout << "Cannot create the file" << endl;
        return 1;
    }
    out << "Ali 81\nSara 92\n";
    out.close();
    ofstream("marks.txt", ios::app) << "Omar 67\n";

    ifstream in("marks.txt");
    string name;
    int marks, total = 0, students = 0;
    while (in >> name >> marks) {
        cout << name << ": " << marks << endl;
        total += marks;
        students++;
    }
    cout << "Average: " << double(total) / students << endl;
    return 0;
}
