![CodeOS: boot a PC from a USB stick, write C++, and run it in a sandbox. The graphs on the right are from a real run of the six tests.](docs/images/banner.png)

# CodeOS

CodeOS is a small Linux system that boots from a USB stick. You write a C++ program, compile it with g++, and run it in a sandbox, so a program that loops forever or eats all the memory is stopped instead of freezing the computer.

**[Visit the website](https://mabdullah-ismail.github.io/codeos/)** to try the six tests in your browser and see the slides.

It is a university Operating Systems Lab project. The sandbox, `codeos-run`, is about 360 lines of C++ that use Linux system calls directly.

![Recording of the app: a program that loops forever is compiled, run and stopped by the CPU limit, then all six tests are contained](docs/images/demo.gif)

*Recorded from CodeOS running in a virtual machine, at real speed. There is also a [still screenshot](docs/images/app-in-vm.png).*

**Contents:** [Try it](#try-it) · [Use it](#use-it) · [How it works](#how-it-works) · [Results](#results) · [Limits of this project](#limits-of-this-project) · [Folders](#folders) · [Team](#team) · [Credits](#credits)

## Try it

You need a 64-bit Linux PC with KVM, about 12 GB of free disk space and an internet connection. We used Ubuntu 26.04.

**1. Install the tools**

```bash
sudo apt install build-essential git curl wget rsync file bc cpio unzip libssl-dev libelf-dev docker.io qemu-system-x86 ovmf
sudo usermod -aG docker,kvm $USER
```

Log out and in again, so that you can use Docker and KVM.

**2. Build the image**

```bash
git clone https://github.com/mabdullah-ismail/codeos.git
cd codeos
scripts/build.sh
```

The first build takes a long time, because it compiles Linux and Qt. On our laptop (Intel Core i5-8350U) it took about 80 minutes, with most downloads already saved. The result is `~/codeos-build/output/images/codeos.img`. To build somewhere else, set `CODEOS_BUILD` to a folder whose path has no spaces.

**3. Start it in a virtual machine**

```bash
scripts/run-vm.sh
```

Changes made inside the virtual machine are thrown away when it closes.

<details>
<summary><b>Put it on a real USB stick</b></summary>

<br>

**This erases the whole USB stick.** Choosing the wrong disk erases that disk instead, so check the name and size first:

```bash
lsblk -o NAME,SIZE,MODEL,TRAN,MOUNTPOINTS
```

Unmount every partition of the stick. Then write the image, replacing `sdX` with your USB stick:

```bash
sudo dd if=$HOME/codeos-build/output/images/codeos.img of=/dev/sdX bs=4M oflag=direct conv=fsync status=progress
```

Turn Secure Boot off on the PC, because our bootloader is not signed, and choose the USB stick in the boot menu. The PC must support UEFI.

</details>

## Use it

| Key or button | What it does |
|---|---|
| **F5** | Compile and run the program |
| **F9** | Run the six sandbox tests |
| **F8** | Stop the program |
| **Input** box | What the program will read with `cin`; type it before running |
| **Export** | Copy your files to the `CODEOS` drive, which other computers can open |
| **Text mode** | Close the app and get a login (`root`, no password); `exit` brings the app back |

The graphs show how close the program is to each limit. The dashed line is the limit.

In text mode you can use the sandbox directly:

```bash
cd /data/jail/home/sandbox      # programs in the sandbox see this as /home/sandbox
vi hello.cpp
codeos-run --cpu 20 --wall 30 --mem 1024 -- g++ -o hello hello.cpp
codeos-run -- ./hello
codeos-run -- /opt/tests/fork-bomb
```

Run `codeos-run` with no arguments to see its options. There are small practice programs in [src/examples](src/examples).

## How it works

![Diagram: the four partitions of the USB stick, and the four steps from the app to your program](docs/images/how-it-works.png)

Buildroot makes a very small Linux system, but it cannot put a compiler on it. So g++ lives in a separate small Debian folder, the "jail", and programs are compiled and run inside it.

| Linux feature | What it does here |
|---|---|
| `fork`, `exec`, `wait4` | Start the program, wait for it, and get its resource use |
| Pipes | Carry the output, so it can be counted and cut off |
| `setrlimit` | Limits CPU time, memory and number of processes |
| Wall-clock timeout | Stops a program that only sleeps, which a CPU limit never catches |
| Namespaces | Give the program its own process list and no usable network |
| `chroot` | Makes the jail folder look like the whole disk |
| Unprivileged user | Needed because root can escape a `chroot` and ignores the process limit |

**One detail that surprised us:** the first process in a new process namespace ignores most signals, including the one for the CPU limit. So `codeos-run` first starts a tiny "init" process and runs your program as its child. The code is in [src/codeos-run.cpp](src/codeos-run.cpp).

## Results

We wrote six programs that misbehave and ran each one five times with the sandbox and five times without it. Every run used a freshly started virtual machine.

![Bar chart of the seconds until each bad program ended, with and without the sandbox](docs/images/results.png)

| Test | With the sandbox | Without it |
|---|---|---|
| Infinite loop | Stopped by the CPU limit | Still running at 30 s |
| Sleep forever | Stopped by the time limit | Still running at 30 s |
| Memory bomb | Refused more memory at 255 MB | Used 1,949 MB, then was killed |
| Fork bomb | Kept to the process limit, then stopped by the time limit | 15,564 processes; the system could not start any new program |
| Output flood | Cut off at 64 KB | Printed 3.4 GB in 30 s |
| File and network access | Both blocked | Both worked |

All five runs of each test ended the same way. Numbers are medians. Limits: 2 s CPU, 5 s real time, 256 MB memory, 32 processes and 64 KB output. See the [full table](results/2026-12-25-comparison.md), [setup](results/2026-12-25-setup.txt) and [raw data](results/). The git commit named in the setup file is from our private development repository.

To repeat the measurements, which takes about 20 minutes and uses only the virtual machine:

```bash
scripts/run-comparison.sh
```

### On a real laptop

CodeOS also boots from a USB stick on an HP EliteBook 840 G5. All six tests were contained there with an earlier version of the app. With the version of 26 December, a program was edited and exported on the laptop, and the exported file was then opened in Ubuntu. The final version, with the fixes in [docs/bugs-found.md](docs/bugs-found.md), was started from the same USB stick on this laptop on 31 December 2026, and all six tests were contained there too.

![Photo of CodeOS on the laptop screen, running a program that reads a number and a name](docs/images/real-laptop.jpg)

*Photo of the laptop screen, taken before the live graphs were added.*

## Limits of this project

- The 60 measured runs were made in a virtual machine on our laptop. CodeOS also contained all six tests when started directly on that laptop from the USB, but we did not record times there.
- The runs were measured on 25 December 2026, before `codeos-run` got its `--input` option.
- The memory and CPU limits apply to each process, not to the whole program.
- A sandboxed program can still fill the data partition while it runs. The app deletes files left by earlier programs before each compile, so save anything you want to keep as a source file.
- Input for `cin` must be typed before the program runs.
- One program is one `.cpp` file plus headers. Windows-only code such as `conio.h` does not work.
- We tested one laptop model. There is no Wi-Fi support and no support for old BIOS-only PCs.
- This is a learning project. Do not rely on it to run dangerous software.

## Folders

```
src/
  codeos-run.cpp   the sandbox
  gui/             the full-screen app (C++ and Qt)
  tests/           the six misbehaving programs
  examples/        small practice programs
buildroot/         settings for the Linux system and the USB image
jail/              recipe for the Debian folder with g++
scripts/           build, run and measure
results/           raw measurements and the table
docs/              project protocol and images
report/            project report and slides (with PDF copies)
```

[docs/protocol.md](docs/protocol.md) has the design rules, test method, decisions and lessons learned.

## Team

Each member is responsible for explaining one area of the project:

| Member | Area |
|---|---|
| Muhammad Abdullah Ismail (lead) | `codeos-run`, the sandbox core, and integration |
| Muhammad Sufian Zahid | Buildroot system, boot and USB image |
| Mahira Ali | The six tests and what each one shows |
| Kinza Choudhry | Results table, docs and slides |

## Credits

This repository contains only our own code and build settings. The build downloads these projects, which keep their own licences:

| Project | Used for | Licence |
|---|---|---|
| [Buildroot](https://buildroot.org) | Building the system | GPL-2.0 or later |
| [Linux](https://www.kernel.org) | Kernel | GPL-2.0 |
| [GRUB](https://www.gnu.org/software/grub/) | Bootloader | GPL-3.0 or later |
| [BusyBox](https://busybox.net) | Basic command-line tools | GPL-2.0 |
| [Qt 6](https://www.qt.io) | The app's windows | LGPL-3.0 or GPL-2.0 or later, for the main libraries |
| [Debian](https://www.debian.org) | The jail, including [GCC](https://gcc.gnu.org) | Many; GCC is GPL-3.0 or later |
| [DejaVu](https://dejavu-fonts.github.io) | Fonts | Bitstream Vera |

Our own code is under the [MIT licence](LICENSE).
