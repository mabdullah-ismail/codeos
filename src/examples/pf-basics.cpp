// PF: variables, cin, getline, if/else, switch, loops, formatted output.
#include <cmath>
#include <iomanip>
#include <iostream>
#include <string>
using namespace std;

int main() {
    int number;
    char op;
    double a, b;
    string name;

    cout << "Enter an integer: ";
    cin >> number;
    cout << number << (number % 2 == 0 ? " is even" : " is odd") << endl;

    cout << "Enter a calculation such as 6 * 7: ";
    cin >> a >> op >> b;
    switch (op) {
    case '+': cout << a + b << endl; break;
    case '-': cout << a - b << endl; break;
    case '*': cout << a * b << endl; break;
    case '/':
        if (b == 0) cout << "Cannot divide by zero" << endl;
        else cout << fixed << setprecision(2) << a / b << endl;
        break;
    default: cout << "Unknown operator" << endl;
    }

    cin.ignore();  // skip the newline that >> left behind
    cout << "Enter your full name: ";
    getline(cin, name);
    cout << "Hello, " << name << "! Your name has " << name.length() << " characters." << endl;

    for (int row = 1; row <= 4; row++) {
        for (int star = 0; star < row; star++) cout << "*";
        cout << endl;
    }
    int i = 3;
    while (i > 0) cout << i-- << " ";
    do cout << "go!" << endl; while (false);
    cout << "Square root of 2: " << setprecision(4) << fixed << sqrt(2.0) << endl;
    return 0;
}
