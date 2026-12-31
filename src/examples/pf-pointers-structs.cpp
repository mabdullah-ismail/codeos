// PF: pointers, new/delete, C strings, structs and a linked list.
#include <cstring>
#include <iostream>
using namespace std;

struct Student {
    char name[30];
    float gpa;
    Student *next;
};

int main() {
    int count;
    cin >> count;
    int *squares = new int[count];
    for (int i = 0; i < count; i++) *(squares + i) = i * i;
    for (int *p = squares; p < squares + count; p++) cout << *p << " ";
    cout << endl;
    delete[] squares;

    Student *head = nullptr;
    const char *names[] = {"Ali", "Sara", "Omar"};
    for (int i = 0; i < 3; i++) {
        Student *s = new Student;
        strcpy(s->name, names[i]);
        s->gpa = 3.0f + i * 0.25f;
        s->next = head;
        head = s;
    }
    while (head != nullptr) {
        cout << head->name << " (" << strlen(head->name) << "): " << head->gpa << endl;
        Student *old = head;
        head = head->next;
        delete old;
    }
    return 0;
}
