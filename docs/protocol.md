# CodeOS protocol

How we build, test and measure CodeOS. If this file and the original proposal disagree, this file wins.

- **Title:** CodeOS: Bootable USB Linux with a C++ Sandboxed Process Execution Engine
- **Course:** OS Lab, Section A, group OS-A-01
- **Deadline:** 31 December 2026 (planned earlier as about 8 January 2027)

## 1. Goals

**Core**
1. A USB that boots on one real PC (UEFI) and has a writable data partition.
2. On CodeOS itself: write a `.cpp` file, compile it with g++, and run it in the sandbox.
3. `codeos-run`, a C++ program that runs another program under control, using fork/exec/wait4, pipes, setrlimit, a wall-clock timeout, an unprivileged user, namespaces, chroot and getrusage accounting.
4. Six tests (section 4).
5. A table comparing each test with and without limits.

**Extras, only if the core is finished:** the full-screen app (done, tested in the VM), then cgroups, BIOS boot, seccomp.

**Not included:** Python, NASM or any other sandbox language (professor's ruling).

## 2. Design

| Part | Job |
|---|---|
| Buildroot system | Kernel, init and basic tools. Boots the PC and holds `codeos-run`. |
| Debian jail | A small Debian folder containing g++. Programs are compiled and run inside it through chroot. |
| `codeos-gui` | Full-screen app written with Qt. Edits programs, and compiles and runs them only through `codeos-run`. |
| `codeos-run` | Starts the program, applies the limits, collects output, stops it if needed, reports usage. |

Buildroot cannot provide a compiler on the target system, which is why the jail exists.

Design rules:
- `codeos-run` starts as root to set up namespaces and chroot, then must switch to an unprivileged user before exec. Root can escape a chroot and is not held by the process-count limit.
- `RLIMIT_CPU` does not stop a sleeping program, so a separate wall-clock timeout is required.
- `setrlimit` memory limits apply to each process, not to the whole group. We state this as a limitation unless cgroups are added.
- Compiling needs looser limits than running, because g++ uses much more memory than a typical test.

**Fallback:** if g++ does not work in the jail by 30 December, we compile static binaries on a laptop and run them on CodeOS.

## 3. Where we test

- **QEMU virtual machine:** daily development, all six tests and every number in the comparison table.
- **Real PC from USB:** boot, compile and run one program, and show one or two limited tests being stopped.
- Tests without limits run **only in the VM**, never on a laptop or the real PC.

**First real PC boot, 25 Dec 2026:** HP EliteBook 840 G5, UEFI, Secure Boot off, SanDisk Cruzer Fit USB. The infinite loop was stopped by the CPU limit, and file and network access were blocked.

**USB with the app, 26 Dec 2026:** the USB matches the image byte for byte. Booted from the USB in the VM, the app compiled and ran a program and all six tests were contained; the text-only boot entry also works.

**App on the real PC, 26 Dec 2026:** same HP EliteBook 840 G5, app with the earlier look. The app compiled and ran `hello.cpp` and a new program written on the laptop (`Hi.cpp`), and all six limited tests were contained. Shown in Abdullah's photos. `Hi.cpp` asks for a number with `cin`, but the app had no way to type input to a program, so an Input box was added the same day.

**PF and OOP check, 26 Dec 2026 (VM):** the seven programs in `src/examples` gave the same output in CodeOS as on the laptop's own g++. All six tests were still contained.

**USB with the new look and Input box, 26 Dec 2026:** the USB matches the image byte for byte. Booted from the USB in the VM, a program read its input with `cin` and all six tests were contained. On the HP EliteBook 840 G5 the same day, a program written there by Abdullah read a number and a name from the Input box and exited with code 0 (photos). The six tests were not photographed on the real PC with this version; they were with the version before it.

**Export, rename, delete and live graphs, 26 Dec 2026 (VM):** exported files were read back from the FAT partition outside the VM, files survived a power-off, and all six tests were contained.

**USB with Export and graphs, 26 Dec 2026:** the USB matches the image byte for byte. Booted from the USB in the VM, `hello.cpp` compiled and ran, all six tests were contained with the live graphs showing, and Export reported one file copied. On the HP EliteBook 840 G5 the same day, Abdullah edited `hello.cpp` in the app and exported it; the file was then opened on Ubuntu from the `CODEOS` drive. Abdullah reported that everything else also worked there; no photos of this version are on file yet.

## 4. Tests

| Test | What it does | Expected with protection |
|---|---|---|
| Infinite loop | Uses CPU forever | Stopped by the CPU limit |
| Sleep | Waits without using CPU | Stopped by the wall-clock timeout |
| Memory bomb | Keeps allocating memory | Allocation fails or the program is stopped |
| Fork bomb | Keeps creating processes | fork fails at the process limit; the rest are cleaned up |
| Output flood | Prints forever | Output is cut off and the program is stopped |
| File/network access | Tries to read a file outside the jail and to open a connection | Both attempts fail |

## 5. How results are measured

- "With limits" and "without limits" use the same program, VM image, CPU cores and RAM. Only the protection settings change.
- Run each test 5 times in each mode and report the median. Keep all raw runs.
- Record: outcome, wall time, CPU time, peak memory and context switches. Usage comes from `wait4`/`getrusage`; wall time from a monotonic clock.
- File/network access is judged by outcome only.
- Runs without limits may never end, so they get a fixed cut-off from outside the VM. Report these as "did not stop within the cut-off", not as a finishing time. If the VM freezes, write that down as the outcome.
- Limits, fixed on 25 Dec 2026 before the first recorded run: 2 s CPU, 5 s wall clock, 256 MB memory, 32 processes, 64 KB output. Cut-off for runs without protection: 30 s.
- "Without limits" also means without the jail (`--no-limits --no-jail`), so the file and network test has something to reach.
- Every run starts in a freshly booted VM. Also record the number of processes and whether the VM can still start a program.
- With every set of results, record the date, git commit, VM settings, limit values, and kernel and g++ versions.
- The report must say that the numbers come from a VM.

## 6. Data and file rules

- Never edit raw results by hand. Corrections go in a new file or in the script that makes the table.
- Do not commit disk images, the Debian jail or Buildroot output. Commit the steps that recreate them.
- Keep the Buildroot build outside this project: the space in "Os Lab" can break builds.
- Before writing to a USB, its owner confirms the exact device. Writing erases it.

## 7. Naming

- Files and folders: lowercase with hyphens, for example `fork-bomb.cpp`.
- Raw results: `results/YYYY-MM-DD-<test>-<limited|unlimited>.csv`.
- Commit messages: short and in the present tense, for example "Add wall-clock timeout".

## 8. Planned timeline

| Dates | Goal |
|---|---|
| 25-26 Dec | Setup files, start the Buildroot build |
| 27-30 Dec | QEMU boot, g++ working in the jail, first USB boot |
| 28 Dec-1 Jan | Basic `codeos-run`: run, pipes, limits, timeout |
| 1-3 Jan | Namespaces, chroot, unprivileged user |
| 3-5 Jan | Six tests, comparison table |
| 6 Jan | Final USB image; no new features after this |
| 7-8 Jan | Docs and slides |

## 9. Decisions

| Date | Decision |
|---|---|
| Recorded 22 Dec 2026 | Professor approved with modifications: keep the Buildroot USB boot, C/C++ only, add a comparison table |
| 25 Dec 2026 | C++ rather than Rust, because of the C/C++ ruling |
| 25 Dec 2026 | g++ on the pendrive is part of the core |
| 25 Dec 2026 | Testing and measurements in a VM, plus one real USB boot |
| 26 Dec 2026 | Full-screen C++ app rather than a full desktop: smaller and less that can fail |
| 26 Dec 2026 | Retro window look for the app; only its appearance changed. |
| 26 Dec 2026 | Program input is typed before the run and passed as a read-only file (`codeos-run --input`). The sandbox never gets the terminal. Without `--input`, programs still get empty input, as in the recorded comparison |
| 26 Dec 2026 | The app handles `.h` files. A program is one `.cpp` plus headers; several `.cpp` files are not linked together |
| 26 Dec 2026 | Export to a FAT32 partition, so code can be opened on any computer. It is mounted only while copying, and each export gets a new folder |
| 26 Dec 2026 | Live graphs of the five limits. The app reads `/proc` for processes of the sandbox user every 40 ms, so `codeos-run` and the recorded results are unchanged. CPU and memory show the largest process, because those limits are per process |
| 26 Dec 2026 | No internet access: it needs firmware for each Wi-Fi card, and blocking the network is one of our tests |
| 31 Dec 2026 | We submit a zip file, a GitHub repository and the USB |

## 10. Lessons learned

Add the date, what went wrong and what we changed.

- 25 Dec 2026: The process limit counts every process the user owns, so on a laptop it blocks the first fork. Test it in the VM, where the sandbox user owns nothing else.
- 25 Dec 2026: The kernel ignores most signals sent to process 1 of a PID namespace, including the CPU-limit signal. So `codeos-run` starts a small init as process 1 and runs the program as its child.
- 25 Dec 2026: The USB was written while its old partition was still mounted, and Linux then overwrote 4 KB of the boot partition with old data. Close the Files app, make sure the unmount succeeds before writing, and compare the USB with the image afterwards.
- 25 Dec 2026: Closing the editor killed a long build. Run long builds in a separate terminal.
- 30 Dec 2026: A program that kept writing files filled the data partition, and then g++ could not compile anything, even after a restart. The app now deletes files owned by the sandbox user before each compile. Tested in the VM: the old image failed on `hello.cpp`, the new one compiled it.
- 30 Dec 2026: With the output limit raised to 1024 KB, a program that printed forever froze the app, because it redrew all the output for each new piece. It now shows only the end while a program runs, and breaks lines longer than 1000 characters. `codeos-run` did not change.
- 30 Dec 2026: The first cleanup left about 24,000 nested folders on the disk, which only a look at the disk showed. The app now empties folders one level at a time. All three bugs are described in [bugs-found.md](bugs-found.md).
