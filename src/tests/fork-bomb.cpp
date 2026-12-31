// Every process keeps creating more processes. Expected: fork is refused at the
// process limit, then the timeout removes them all.

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <unistd.h>

int main() {
    pid_t first = getpid();
    while (true) {
        if (fork() < 0) {
            // Only the original process reports, to keep the output short.
            if (getpid() == first) {
                printf("fork refused: %s\n", strerror(errno));
                fflush(stdout);
            }
            while (true) pause();
        }
    }
}
