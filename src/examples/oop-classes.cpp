// OOP: constructors, destructor, deep copy, static and const members, friend, operators.
#include <cstring>
#include <iostream>
using namespace std;

class Text {
public:
    Text(const char *s = "") : data(new char[strlen(s) + 1]) { strcpy(data, s); alive++; }
    Text(const Text &other) : Text(other.data) {}
    Text &operator=(const Text &other) {
        if (this != &other) {
            delete[] data;
            data = new char[strlen(other.data) + 1];
            strcpy(data, other.data);
        }
        return *this;
    }
    ~Text() { delete[] data; alive--; }
    static int count() { return alive; }

private:
    char *data;
    static int alive;
    friend ostream &operator<<(ostream &out, const Text &t) { return out << t.data; }
};
int Text::alive = 0;

class Fraction {
public:
    Fraction(int top = 0, int bottom = 1) : top(top), bottom(bottom) {}
    Fraction operator+(const Fraction &o) const {
        return Fraction(top * o.bottom + o.top * bottom, bottom * o.bottom);
    }
    bool operator==(const Fraction &o) const { return top * o.bottom == o.top * bottom; }
    Fraction &operator++() { top += bottom; return *this; }
    friend istream &operator>>(istream &in, Fraction &f) {
        char slash;
        return in >> f.top >> slash >> f.bottom;
    }
    friend ostream &operator<<(ostream &out, const Fraction &f) {
        return out << f.top << "/" << f.bottom;
    }

private:
    int top, bottom;
};

int main() {
    {
        Text a("first"), b = a, c;
        c = b;
        a = Text("changed");
        cout << a << " " << b << " " << c << ", objects: " << Text::count() << endl;
    }
    cout << "Objects after the block: " << Text::count() << endl;

    Fraction x, y;
    cin >> x >> y;
    cout << x << " + " << y << " = " << x + y << endl;
    cout << boolalpha << (Fraction(1, 2) == Fraction(2, 4)) << " " << ++x << endl;
    return 0;
}
