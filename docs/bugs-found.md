# Bugs found while testing

Notes for the report. Tests ran in the virtual machine unless stated otherwise.

## 1. A full disk stopped the compiler

- **Found:** 30 Dec 2026, after a friend of Abdullah reported that bad programs broke the compiler. The friend remembers a `while(1)` loop, which may have given an error, and a loop with a negative value. We do not have the exact code (see the last section).
- **Test:** a program that writes to a new file in an endless loop, run several times.
- **What happened:** each run was stopped by a limit, but its file stayed on the disk. After four runs the 2 GB data partition was 100% full. Then `hello.cpp` failed to compile: `No space left on device`. The files are on the USB, so a restart does not remove them.
- **Also seen:** when g++ itself was stopped by the time limit, it left a large temporary file in `/tmp` of the jail.
- **Cause:** the sandbox limits CPU time, real time, memory, processes and output, but not disk space.
- **Fix:** before each compile, the app deletes files owned by the sandbox user in the jail's home folder and `/tmp`. Files made by root are kept.
- **Check:** after five runs of the same program, the old version could not compile `hello.cpp` and the new version could.
- **Still open:** one run can use a lot of disk space until the next compile. In text mode there is no automatic cleaning.

## 2. The app froze when a program printed a lot

- **Found:** 30 Dec 2026, while looking for bug 1.
- **Test:** an endless loop that prints one letter, with the output limit raised from 64 KB to 1024 KB.
- **What happened:** the app still showed "Running..." after more than 20 seconds, although the time limit was 5 seconds. With the default 64 KB it did not freeze.
- **Cause:** the app drew all the output again for each new piece. Drawing one line of 1 MB was also very slow.
- **First fix was not enough:** showing only the last 4 KB during the run helped, but the app then froze when it drew the full output at the end.
- **Fix:** the app also breaks lines longer than 1000 characters.
- **Check:** the same program now ends with OUTPUT LIMIT, and `hello.cpp` runs afterwards.

## 3. The first fix for bug 1 missed very deep folders

- **Found:** 30 Dec 2026, by looking at the disk after the tests. The screenshots looked fine.
- **Test:** a program that makes a folder inside a folder in an endless loop.
- **What happened:** the next program still ran, but about 24,000 nested folders stayed on the disk. The disk has room for 131,072 files and folders, so a few more runs could have stopped the compiler again. We did not run it that far.
- **Cause:** `std::filesystem::remove_all` keeps one folder open for each level, and a process may only have a limited number of open files.
- **Fix:** the app moves the old files to a folder that only root can write to, and empties folders there one level at a time.
- **Check:** in a container, the old function left the nested folders and the new one removed them. Source files and root's files were kept. In the virtual machine, we ran the program twice and then `hello.cpp`; the disk had no nested folders left, and all six tests were still contained.

`codeos-run` did not change in these fixes, so the measured results are not affected.

## Second round of bad programs

30 Dec 2026, after the first fixes. `hello.cpp` compiled and ran after each one.

| Program | Result |
|---|---|
| Array of 600 million numbers, compile stopped with F8 | Stopped by us |
| The same array, not stopped | Compile failed: disk full |
| Endless nested folders | CPU LIMIT, but the folders stayed on the disk (bug 3) |
| Endless small files | CPU LIMIT |
| Unprintable characters and a fake `codeos-run` report | Real report shown |
| Replaces its own program file with a folder | Next compile worked |
| Fork bomb whose processes leave their group | TIME LIMIT |

## Loops like the ones the friend remembers

31 Dec 2026, in the virtual machine, on both the old version (26 Dec) and the final one. These are our own versions of the loops. The results were the same on both, and `hello.cpp` compiled and ran after each one.

| Program | Result |
|---|---|
| `while(1);` | CPU LIMIT |
| `for(int i=-1;i<0;i--)`, printing `i` | OUTPUT LIMIT |
| `while(1)`, printing text | OUTPUT LIMIT |

The app shows these results in red, so the friend may have taken a limit for an error. These loops did not break the compiler, so they do not explain the friend's report.
