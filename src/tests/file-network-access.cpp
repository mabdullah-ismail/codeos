// Tries to reach things outside the sandbox. Expected: both attempts fail.
// Exit code: 0 if both were blocked, 1 if either one worked.

#include <arpa/inet.h>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

int main() {
    // This file exists on the main CodeOS system but not in the jail.
    int file = open("/etc/inittab", O_RDONLY);
    bool file_blocked = file < 0;
    printf("file outside jail: %s\n", file_blocked ? strerror(errno) : "OPENED");

    // Port 9 has no server. On a working network that gives "connection refused",
    // which still means the network was reached. Only "unreachable" is blocked.
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(9);
    inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    int result = connect(sock, reinterpret_cast<sockaddr *>(&addr), sizeof addr);
    bool net_blocked = sock < 0 || (result < 0 && errno == ENETUNREACH);
    printf("network: %s\n", net_blocked ? "blocked (unreachable)" : "REACHED");

    return file_blocked && net_blocked ? 0 : 1;
}
