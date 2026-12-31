// PF: arrays, 2D arrays, functions, references, default values, overloading, recursion.
#include <iostream>
using namespace std;

void bubbleSort(int values[], int size) {
    for (int i = 0; i < size - 1; i++)
        for (int j = 0; j < size - 1 - i; j++)
            if (values[j] > values[j + 1]) swap(values[j], values[j + 1]);
}
int binarySearch(const int values[], int size, int wanted) {
    int low = 0, high = size - 1;
    while (low <= high) {
        int middle = (low + high) / 2;
        if (values[middle] == wanted) return middle;
        if (values[middle] < wanted) low = middle + 1;
        else high = middle - 1;
    }
    return -1;
}
long long factorial(int n) { return n <= 1 ? 1 : n * factorial(n - 1); }
int fibonacci(int n) { return n < 2 ? n : fibonacci(n - 1) + fibonacci(n - 2); }
void addOne(int &value) { value++; }
int area(int width, int height = 1) { return width * height; }
double area(double radius) { return 3.14159 * radius * radius; }

int main() {
    const int SIZE = 6;
    int values[SIZE];
    for (int i = 0; i < SIZE; i++) cin >> values[i];
    bubbleSort(values, SIZE);
    for (int value : values) cout << value << " ";
    cout << endl << "Position of 42: " << binarySearch(values, SIZE, 42) << endl;

    int matrix[2][3] = {{1, 2, 3}, {4, 5, 6}};
    for (int column = 0; column < 3; column++) {
        for (int row = 0; row < 2; row++) cout << matrix[row][column] << "\t";
        cout << endl;
    }
    int count = 9;
    addOne(count);
    cout << count << " " << factorial(10) << " " << fibonacci(20) << endl;
    cout << area(5) << " " << area(5, 4) << " " << area(1.5) << endl;
    return 0;
}
