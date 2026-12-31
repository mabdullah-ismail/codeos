// Waits forever using almost no CPU. Expected: the CPU limit never triggers, so
// the wall-clock timeout stops it.

#include <unistd.h>

int main() {
    while (true) pause();  // sleeps until a signal arrives
}
