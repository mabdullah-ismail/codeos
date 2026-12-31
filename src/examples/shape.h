#pragma once
#include <iostream>
#include <string>

// An abstract class: area() has no body, so only derived classes can be created.
class Shape {
public:
    Shape(std::string name) : name(name) {}
    virtual ~Shape() { std::cout << name << " destroyed" << std::endl; }
    virtual double area() const = 0;
    virtual void print() const { std::cout << name << ", area " << area() << std::endl; }

protected:
    std::string name;
};
