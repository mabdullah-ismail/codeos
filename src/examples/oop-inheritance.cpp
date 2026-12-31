// OOP: a class in a header, inheritance, polymorphism, dynamic_cast, the diamond problem.
#include "shape.h"
using namespace std;

class Circle : public Shape {
public:
    Circle(double r) : Shape("Circle"), r(r) {}
    double area() const override { return 3.14159 * r * r; }

private:
    double r;
};
class Rectangle : public Shape {
public:
    Rectangle(double w, double h, string name = "Rectangle") : Shape(name), w(w), h(h) {}
    double area() const override { return w * h; }

private:
    double w, h;
};
class Square : public Rectangle {
public:
    Square(double side) : Rectangle(side, side, "Square") {}
    void print() const override { cout << "All sides equal. "; Rectangle::print(); }
};

class Person { public: int id = 7; };
class Student : public virtual Person {};
class Teacher : public virtual Person {};
class Assistant : public Student, public Teacher {};  // virtual: only one Person inside

int main() {
    Shape *shapes[] = {new Circle(2), new Rectangle(3, 4), new Square(5)};
    for (Shape *s : shapes) {
        s->print();
        if (dynamic_cast<Rectangle *>(s)) cout << "  is a Rectangle" << endl;
        delete s;
    }
    cout << "Assistant id: " << Assistant().id << endl;
    return 0;
}
