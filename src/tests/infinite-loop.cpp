// Uses the CPU forever. Expected: stopped by the CPU limit.

int main() {
    // volatile stops the compiler from optimising the empty loop away
    volatile unsigned long n = 0;
    while (true) n = n + 1;
}
