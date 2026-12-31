// Allocates memory until it is refused. Expected: refused near the memory limit.

#include <cstdio>
#include <cstring>
#include <new>

int main() {
    const size_t MB = 1024 * 1024;
    for (int total = 0;; total++) {
        char *block = new (std::nothrow) char[MB];
        if (!block) {
            printf("memory refused after %d MB\n", total);
            return 1;
        }
        // Linux only hands out real memory when it is written to.
        memset(block, 1, MB);
    }
}
