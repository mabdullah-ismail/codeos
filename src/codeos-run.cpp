// codeos-run: run a program with resource limits and report what it used.
//
// Three processes are involved:
//   supervisor  reads the output through pipes, enforces the timeout, and
//               collects usage with wait4
//   init        process 1 of the sandbox's own namespaces; sets up the jail,
//               starts the program and waits for it
//   program     applies the limits, drops to an unprivileged user, then execs
// With --no-jail there is no init: the supervisor starts the program directly.

#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>

#include <fcntl.h>
#include <grp.h>
#include <getopt.h>
#include <poll.h>
#include <sched.h>
#include <sys/mount.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

extern "C" {  // some glibc versions do not mark this header for C++ use
#include <sys/pidfd.h>
}

// The "sandbox" user created in jail/Dockerfile.
constexpr uid_t SANDBOX_UID = 1000;
constexpr const char *SANDBOX_HOME = "/home/sandbox";

struct Limits {
    bool enabled = true;
    long cpu_s = 2;       // CPU time, per process
    long wall_s = 5;      // real time, whole run
    long mem_mb = 256;    // address space, per process
    long procs = 32;      // processes owned by this user (not enforced for root)
    long output_kb = 64;  // stdout + stderr together
};

[[noreturn]] static void die(const char *what) {
    fprintf(stderr, "codeos-run: %s: %s\n", what, strerror(errno));
    exit(2);
}

[[noreturn]] static void usage() {
    fprintf(stderr,
            "Usage: codeos-run [options] -- program [args...]\n"
            "  --cpu SECONDS    CPU time limit (default 2)\n"
            "  --wall SECONDS   real time limit (default 5)\n"
            "  --mem MB         memory limit per process (default 256)\n"
            "  --procs N        process limit for this user (default 32)\n"
            "  --output KB      output limit (default 64)\n"
            "  --input FILE     what the program reads from cin (default: nothing)\n"
            "  --jail DIR       run inside this folder (default /data/jail; needs root)\n"
            "  --no-jail        no namespaces, chroot or user switch\n"
            "  --no-limits      turn all limits off (use only in the VM)\n");
    exit(2);
}

static long parse_positive(const char *text) {
    char *end;
    errno = 0;
    long n = strtol(text, &end, 10);
    // The upper bound keeps the later MB-to-bytes conversion from overflowing.
    if (errno || end == text || *end || n <= 0 || n > 1000000) usage();
    return n;
}

// Monotonic time never jumps when the system clock is changed.
static double now() {
    timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

static double seconds(const timeval &t) { return t.tv_sec + t.tv_usec / 1e6; }

// ---------- Child side ----------

static bool set_limit(__rlimit_resource resource, rlim_t soft, rlim_t hard) {
    rlimit r{soft, hard};
    return setrlimit(resource, &r) == 0;
}

static bool apply_limits(const Limits &lim) {
    rlim_t mem = rlim_t(lim.mem_mb) * 1024 * 1024;
    // At the soft CPU limit the kernel sends SIGXCPU, which a program can
    // ignore. At the hard limit it sends SIGKILL, which it cannot.
    return set_limit(RLIMIT_CPU, lim.cpu_s, lim.cpu_s + 1) &&
           set_limit(RLIMIT_AS, mem, mem) &&
           set_limit(RLIMIT_NPROC, lim.procs, lim.procs) &&
           set_limit(RLIMIT_CORE, 0, 0);
}

// Sent to the supervisor if anything fails before exec. The pointer is valid
// there too, because fork gave both processes the same memory layout.
struct StartError {
    int code;
    const char *step;
};

[[noreturn]] static void fail(int error_pipe, const char *step) {
    StartError e{errno, step};
    if (write(error_pipe, &e, sizeof e) < 0) {}
    _exit(127);
}

// Runs in init, as root. Isolates it from the rest of the system.
static void enter_jail(const std::string &jail, int error_pipe) {
    // New mount table, network (with no usable interfaces), IPC and hostname.
    // The PID namespace was already created by the supervisor.
    if (unshare(CLONE_NEWNS | CLONE_NEWNET | CLONE_NEWIPC | CLONE_NEWUTS))
        fail(error_pipe, "unshare");
    // Keep our mounts private, so they vanish with the sandbox.
    if (mount(nullptr, "/", nullptr, MS_REC | MS_PRIVATE, nullptr))
        fail(error_pipe, "make mounts private");
    // A /proc for the new PID namespace shows only the sandbox's processes.
    if (mount("proc", (jail + "/proc").c_str(), "proc", MS_NOSUID | MS_NODEV | MS_NOEXEC, nullptr))
        fail(error_pipe, "mount /proc");
    // A bind mount needs an existing file to cover, so create an empty one.
    std::string null = jail + "/dev/null";
    close(open(null.c_str(), O_WRONLY | O_CREAT | O_CLOEXEC, 0666));
    if (mount("/dev/null", null.c_str(), nullptr, MS_BIND, nullptr))
        fail(error_pipe, "mount /dev/null");
    if (sethostname("sandbox", 7)) fail(error_pipe, "sethostname");
    // chdir matters: a working directory outside the new root would be a way out.
    if (chroot(jail.c_str()) || chdir(SANDBOX_HOME)) fail(error_pipe, "chroot");
}

// Gives up root for good. Root could escape the chroot and ignore RLIMIT_NPROC.
// Groups go first, because changing them needs root.
static bool drop_root() {
    return setgroups(0, nullptr) == 0 && setresgid(SANDBOX_UID, SANDBOX_UID, SANDBOX_UID) == 0 &&
           setresuid(SANDBOX_UID, SANDBOX_UID, SANDBOX_UID) == 0 &&
           prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0) == 0;  // setuid programs gain nothing
}

// Runs in the child. An empty jail means --no-jail.
[[noreturn]] static void run_child(const Limits &lim, const std::string &jail, const char *input,
                                   char **argv, int out, int err, int error_pipe,
                                   int status_pipe) {
    setpgid(0, 0);                      // own group, so all its processes can be killed
    prctl(PR_SET_PDEATHSIG, SIGKILL);   // die if the supervisor dies (e.g. Ctrl-C)

    // Opened before entering the jail, and read-only, so the program can read this
    // one file but not change it or reach the folder it is in.
    int in = open(input, O_RDONLY | O_CLOEXEC);
    if (in < 0) fail(error_pipe, input);
    if (dup2(in, STDIN_FILENO) < 0 || dup2(out, STDOUT_FILENO) < 0 ||
        dup2(err, STDERR_FILENO) < 0)
        fail(error_pipe, "connect pipes");
    // Any other open file would leak into the sandbox, so close them all at exec.
    close_range(3, ~0U, CLOSE_RANGE_CLOEXEC);

    if (!jail.empty()) {
        enter_jail(jail, error_pipe);
        pid_t program = fork();
        if (program < 0) fail(error_pipe, "fork");
        if (program > 0) {
            // We are init. The program cannot be process 1 itself, because the
            // kernel ignores most signals sent to process 1, such as SIGXCPU.
            close(error_pipe);
            int status;
            while (wait(&status) != program) {}  // also reaps orphaned processes
            if (write(status_pipe, &status, sizeof status) < 0) {}
            _exit(0);  // when init exits, the kernel kills the rest of the sandbox
        }
    }

    if (lim.enabled && !apply_limits(lim)) fail(error_pipe, "set limits");
    if (!jail.empty()) {
        if (!drop_root()) fail(error_pipe, "drop root");
        clearenv();
        setenv("PATH", "/usr/local/bin:/usr/bin:/bin", 1);
        setenv("HOME", SANDBOX_HOME, 1);
    }
    execvp(argv[0], argv);  // returns only if it failed
    fail(error_pipe, argv[0]);
}

// ---------- Parent side ----------

static void write_all(int fd, const char *p, size_t n) {
    while (n > 0) {
        ssize_t w = write(fd, p, n);
        if (w < 0) die("write");
        p += w;
        n -= w;
    }
}

// Copies what is waiting in a pipe to our own output, up to `budget` bytes.
// Closes the pipe (fd becomes -1) at end of file. Returns false if over budget.
static bool forward(int &fd, int to, long &budget, bool limited) {
    char buf[4096];
    ssize_t n = read(fd, buf, sizeof buf);
    if (n < 0) {
        if (errno == EAGAIN || errno == EINTR) return true;
        die("read");
    }
    if (n == 0) {
        close(fd);
        fd = -1;
        return true;
    }
    bool over = limited && n > budget;
    if (over) n = budget;
    write_all(to, buf, n);
    budget -= n;
    return !over;
}

int main(int argc, char **argv) {
    Limits lim;
    std::string jail = "/data/jail";
    const char *input = "/dev/null";
    const option options[] = {
        {"cpu", required_argument, nullptr, 'c'},   {"wall", required_argument, nullptr, 'w'},
        {"mem", required_argument, nullptr, 'm'},   {"procs", required_argument, nullptr, 'p'},
        {"output", required_argument, nullptr, 'o'}, {"no-limits", no_argument, nullptr, 'n'},
        {"jail", required_argument, nullptr, 'j'},  {"no-jail", no_argument, nullptr, 'x'},
        {"input", required_argument, nullptr, 'i'},
        {nullptr, 0, nullptr, 0}};
    int opt;
    // "+" stops at the first non-option, so the program keeps its own options.
    while ((opt = getopt_long(argc, argv, "+", options, nullptr)) != -1) {
        switch (opt) {
        case 'c': lim.cpu_s = parse_positive(optarg); break;
        case 'w': lim.wall_s = parse_positive(optarg); break;
        case 'm': lim.mem_mb = parse_positive(optarg); break;
        case 'p': lim.procs = parse_positive(optarg); break;
        case 'o': lim.output_kb = parse_positive(optarg); break;
        case 'n': lim.enabled = false; break;
        case 'i': input = optarg; break;
        case 'j': jail = optarg; break;
        case 'x': jail.clear(); break;
        default: usage();
        }
    }
    if (optind == argc) usage();
    if (!jail.empty() && geteuid() != 0) {
        fprintf(stderr, "codeos-run: the jail needs root (or use --no-jail)\n");
        return 2;
    }

    // O_CLOEXEC closes these in the program at exec, so it only keeps the copies
    // made by dup2. For error_pipe, that close also tells us that exec worked.
    int out[2], err[2], error_pipe[2], status_pipe[2];
    if (pipe2(out, O_CLOEXEC) || pipe2(err, O_CLOEXEC) || pipe2(error_pipe, O_CLOEXEC) ||
        pipe2(status_pipe, O_CLOEXEC))
        die("pipe");

    // From here on, the first child we fork becomes process 1 of a new PID
    // namespace. The supervisor itself stays in the normal one.
    if (!jail.empty() && unshare(CLONE_NEWPID)) die("unshare");

    double start = now();
    pid_t pid = fork();
    if (pid < 0) die("fork");
    if (pid == 0)
        run_child(lim, jail, input, argv + optind, out[1], err[1], error_pipe[1], status_pipe[1]);

    setpgid(pid, pid);  // also done in the child; whichever runs first wins
    close(out[1]);
    close(err[1]);
    close(error_pipe[1]);
    close(status_pipe[1]);

    StartError failed;
    if (read(error_pipe[0], &failed, sizeof failed) > 0) {
        waitpid(pid, nullptr, 0);
        errno = failed.code;
        die(failed.step);
    }

    // A pidfd becomes readable when the child exits, so a single poll() can wait
    // for output, exit and timeout together.
    int pidfd = pidfd_open(pid, 0);
    if (pidfd < 0) die("pidfd_open");
    fcntl(out[0], F_SETFL, O_NONBLOCK);
    fcntl(err[0], F_SETFL, O_NONBLOCK);

    std::string stopped;  // why we stopped it; empty if we did not
    long budget = lim.output_kb * 1024;
    bool exited = false;
    while (!exited && stopped.empty()) {
        int wait_ms = -1;  // wait forever
        if (lim.enabled) {
            double left = start + lim.wall_s - now();
            if (left <= 0) {
                stopped = "TIME LIMIT (wall clock)";
                break;
            }
            wait_ms = int(left * 1000) + 1;
        }
        pollfd fds[] = {{out[0], POLLIN, 0}, {err[0], POLLIN, 0}, {pidfd, POLLIN, 0}};
        if (poll(fds, 3, wait_ms) < 0) {
            if (errno == EINTR) continue;
            die("poll");
        }
        exited = fds[2].revents != 0;
        if ((fds[0].revents && !forward(out[0], STDOUT_FILENO, budget, lim.enabled)) ||
            (fds[1].revents && !forward(err[0], STDERR_FILENO, budget, lim.enabled)))
            stopped = "OUTPUT LIMIT";
    }
    double wall = now() - start;

    // Kill everything left in the group, including background children. In a jail
    // this kills init, which takes down even processes that left the group. This
    // runs before wait4, while the pid is still reserved and cannot be reused.
    kill(-pid, SIGKILL);

    // Pick up output that was still in the pipes when the program exited.
    for (int i = 0; i < 2 && stopped.empty(); i++) {
        int &fd = i ? err[0] : out[0];
        pollfd p{fd, POLLIN, 0};
        while (fd >= 0 && stopped.empty() && poll(&p, 1, 0) > 0)
            if (!forward(fd, i ? STDERR_FILENO : STDOUT_FILENO, budget, lim.enabled))
                stopped = "OUTPUT LIMIT";
    }

    int status;
    rusage ru;
    if (wait4(pid, &status, 0, &ru) < 0) die("wait4");
    // In a jail, wait4 gives init's status. The program's own status comes through
    // the pipe, which is empty if we killed init first.
    if (!jail.empty() && read(status_pipe[0], &status, sizeof status) < 0) die("read status");

    double cpu = seconds(ru.ru_utime) + seconds(ru.ru_stime);
    int sig = WIFSIGNALED(status) ? WTERMSIG(status) : 0;
    std::string outcome;
    if (!stopped.empty())
        outcome = stopped;
    else if (lim.enabled && (sig == SIGXCPU || (sig == SIGKILL && cpu >= lim.cpu_s)))
        outcome = "CPU LIMIT";
    else if (sig)
        outcome = "KILLED by signal " + std::to_string(sig) + " (" + strsignal(sig) + ")";
    else
        outcome = "EXITED with code " + std::to_string(WEXITSTATUS(status));

    fprintf(stderr,
            "\n--- codeos-run report ---\n"
            "outcome:          %s\n"
            "wall time:        %.3f s\n"
            "cpu time:         %.3f s (user %.3f, system %.3f)\n"
            "peak memory:      %ld KB\n"
            "context switches: %ld voluntary, %ld involuntary\n",
            outcome.c_str(), wall, cpu, seconds(ru.ru_utime), seconds(ru.ru_stime),
            ru.ru_maxrss, ru.ru_nvcsw, ru.ru_nivcsw);
    return outcome == "EXITED with code 0" ? 0 : 1;
}
