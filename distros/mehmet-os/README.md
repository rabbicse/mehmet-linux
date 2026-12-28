# Mehmet OS: step-by-step guide for beginners

**Goal:** build Mehmet OS on your own PC, start it, install it on a (virtual) hard disk, and then add your own program to it.

Mehmet OS is a very small Linux system, built by hand. It has the real Linux kernel, and one small C program that does the rest.

![Mehmet OS started from its hard disk](docs/images/disk.png)

**You need:** Ubuntu, a 64-bit PC, about 5 GB of free space, and basic terminal commands (`cd`, `ls`). To understand the code, some C helps.

**Time:** about 45 minutes. A part of that is waiting.

**Is it safe?** Yes. Everything runs in **QEMU**, a program that pretends to be a whole PC. Its hard disk is an ordinary file, so nothing on your real disk can be erased.

(On Windows, Ubuntu in WSL is an option. The commands are the same.)

## The steps

1. [Install the tools](#step-1-install-the-tools)
2. [Get the project](#step-2-get-the-project)
3. [Build the kernel](#step-3-build-the-kernel)
4. [Build Mehmet OS](#step-4-build-mehmet-os)
5. [Start it](#step-5-start-it)
6. [Install it on a hard disk](#step-6-install-it-on-a-hard-disk)
7. [Check that your files stay](#step-7-check-that-your-files-stay)
8. [Understand what you built](#step-8-understand-what-you-built)
9. [Make your first change](#step-9-make-your-first-change)
10. [Add your own program](#step-10-add-your-own-program)
11. [Optional: use Rust or Go instead of C](#step-11-optional-use-rust-or-go-instead-of-c)

Every step tells you what to type and what you should see. If you see something else, look at [If something goes wrong](#if-something-goes-wrong).

## Six words to know first

| Word | Meaning |
|---|---|
| **Kernel** | The core of the system. It controls the memory, the disks, the keyboard and the screen |
| **Bootloader** | The program that loads the kernel when a PC starts. We use **GRUB**, like Ubuntu |
| **init** | The first program that the kernel starts. It is process number 1 (**PID 1**) |
| **ISO** | One file with everything in it, to start a PC from. Ubuntu is downloaded as an ISO too |
| **Live system** | A system that runs from memory. Your files are lost when you switch off |
| **Partition** | A part of a hard disk. The installed system lives in one |

More words: [glossary](../mehmet-linux/docs/GLOSSARY.md).

---

## Step 1: Install the tools

```bash
sudo apt install -y git build-essential nasm qemu-system-x86 grub-common grub-pc-bin xorriso mtools bc bison flex libssl-dev libelf-dev cpio curl e2fsprogs
```

## Step 2: Get the project

```bash
git clone https://github.com/rabbicse/mehmet-linux.git
```

```bash
cd mehmet-linux/distros/mehmet-os
```

**Stay in this folder.** Every command below starts from here. If you open a new terminal, come back to it first.

Make a folder for everything that is generated:

```bash
mkdir -p build
```

## Step 3: Build the kernel

You do this only once.

Download the source code of Linux (about 165 MB):

```bash
curl -fL -o linux-kernel-src/linux-7.4.tar.xz https://cdn.kernel.org/pub/linux/kernel/v7.x/linux-7.4.tar.xz
```

Unpack it. This prints nothing for a while. That is normal:

```bash
tar -xf linux-kernel-src/linux-7.4.tar.xz -C linux-kernel-src
```

Give it a short name:

```bash
ln -s linux-7.4 linux-kernel-src/linux
```

Start with a kernel where almost everything is switched **off**:

```bash
make -C linux-kernel-src/linux O=$PWD/linux-kernel-src/kernel tinyconfig
```

Add the options that Mehmet OS needs. They are in [my.config](linux-kernel-src/my.config):

```bash
cat linux-kernel-src/my.config >> linux-kernel-src/kernel/.config
```

Let the kernel add what those options depend on. Lines with `override: reassigning to symbol` are fine:

```bash
make -C linux-kernel-src/kernel olddefconfig
```

Compile it. This takes a few minutes:

```bash
make -C linux-kernel-src/kernel -j$(nproc) bzImage
```

**You should see**, at the end: `Kernel: arch/x86/boot/bzImage is ready`.

Copy it to the place where the next steps look for it:

```bash
cp linux-kernel-src/kernel/arch/x86/boot/bzImage build/vmlinuz
```

## Step 4: Build Mehmet OS

Two scripts are not in this folder yet. Copy them from the Tiny Linux guide:

```bash
cp ../tiny-linux/scripts/build-iso.sh ../tiny-linux/scripts/run.sh scripts/
```

Build everything:

```bash
bash scripts/build-iso.sh
```

**You should see**, at the end: `All done! The ISO is build/tiny-linux.iso`. (The file has the name of the guide. Inside is Mehmet OS.)

## Step 5: Start it

```bash
bash scripts/run.sh live
```

A window opens. **You should see** a menu, and after 3 seconds the prompt `mehmet#`. (The system calls itself "Mehmet Linux" on the screen.)

![The live system, after typing hello](docs/images/live.png)

Click in the window and type a command, then press Enter. Try these, one at a time:

| Type | What it does |
|---|---|
| `help` | shows the commands |
| `info` | shows the kernel, the memory and where `/` is |
| `ls /bin` | shows the programs |
| `hello` | runs a program |
| `cat /proc/cpuinfo` | shows what the kernel knows about the CPU |
| `poweroff` | switches the virtual PC off |

Look at the line `Root`. It says `RAM (live system)`: this system runs from memory.

**The mouse is stuck in the window?** Press Ctrl+Alt+G.

## Step 6: Install it on a hard disk

Start the ISO again, now together with an empty virtual hard disk:

```bash
bash scripts/run.sh install
```

Wait for the prompt. Then type **in Mehmet OS**:

```text
install vda
```

`vda` is the name of the virtual hard disk. **You should see** four lines with numbers, and then `Done!`:

![The installer](docs/images/install.png)

Switch it off:

```text
poweroff
```

## Step 7: Check that your files stay

Start from the hard disk, without the ISO:

```bash
bash scripts/run.sh disk
```

The line `Root` now says `hard disk (ext4), files are kept`. Test it. Write a file, then switch off:

```text
write /root/note.txt this file stays
```

```text
poweroff
```

Start it again with the same command, `bash scripts/run.sh disk`, and read your file:

```text
cat /root/note.txt
```

**You should see** `this file stays`. You have an operating system that installs itself and keeps your files.

---

## Step 8: Understand what you built

This is what happens when it starts:

```mermaid
flowchart LR
    B["BIOS<br/>finds a disk"] --> G["GRUB<br/>shows the menu"] --> K["Kernel<br/>controls the PC"] --> I["/init<br/>your program"] --> P["mehmet#<br/>prompt"]
```

Each of these pieces comes from a file in this folder. A good order to read them:

| Read | It is | Look for |
|---|---|---|
| [hello.c](applications/hello/hello.c) | a small program | the simplest program in the system |
| [init.c](applications/init/init.c) | PID 1 **and** the prompt | start at `main()`, at the bottom, and read up |
| [initramfs.list](rootfs/initramfs.list) | the list of files in the live system | one line for each file |
| [grub.cfg](iso/grub.cfg) | the menu of the ISO | `linux` loads the kernel, `initrd` loads the files |
| [install.c](applications/installer/install.c) | the installer | the numbered messages: they are the steps |
| [installed.cfg](iso/installed.cfg) | the menu of the installed system | `root=` says which partition is `/` |
| [build-rootfs.sh](scripts/build-rootfs.sh) | makes the files of the installed system | which files it copies |

**There are two systems with the same programs.** This is the most important idea here:

| | Live system | Installed system |
|---|---|---|
| Starts from | the ISO | the hard disk |
| Files are in | memory | a partition on the disk |
| Made by | `rootfs/initramfs.list` | `scripts/build-rootfs.sh` |
| Files after power off | lost | kept |

So a new program must be added in **both** places. You do that in step 10.

**What about [boot.asm](bootloader/boot.asm)?** It is not a part of the system. It is an exercise that shows what happens *before* an operating system: a program of 512 bytes that the BIOS starts directly. Try it:

```bash
nasm -f bin bootloader/boot.asm -o build/boot.bin
```

```bash
qemu-system-x86_64 -drive format=raw,file=build/boot.bin
```

## Step 9: Make your first change

Open `init.c`:

```bash
nano applications/init/init.c
```

Find this line (Ctrl+W searches):

```c
        printf("\nmehmet# ");
```

Change `mehmet#` to your own name, for example `sara#`. Save with Ctrl+O and Enter, and leave with Ctrl+X. Then build and start:

```bash
bash scripts/build-iso.sh
```

```bash
bash scripts/run.sh live
```

**You should see** your own prompt. The kernel was not compiled again, so this took only seconds.

The system on the hard disk still has the old prompt. To update it, do [step 6](#step-6-install-it-on-a-hard-disk) again. That erases the files on the virtual disk.

## Step 10: Add your own program

Let's add a program that counts down. Make a folder and a file:

```bash
mkdir -p applications/countdown
```

```bash
nano applications/countdown/countdown.c
```

```c
#include <stdio.h>
#include <unistd.h>

int main(void)
{
    for (int i = 5; i > 0; i--) {
        printf("%d ...\n", i);
        sleep(1);
    }
    printf("Lift-off!\n");
    return 0;
}
```

Now tell the project about it, in three files.

**1. Compile it.** In `scripts/build-iso.sh`, add this line under the two other `gcc` lines:

```bash
gcc -static -O2 -Wall -o build/countdown applications/countdown/countdown.c
```

`-static` puts the C library inside the program. Mehmet OS has no `/lib` folder, so a program must bring everything with it.

**2. Put it in the live system.** In `rootfs/initramfs.list`, add this as a new line at the end:

```text
file    /bin/countdown           build/countdown  0755  0 0
```

**3. Put it in the installed system.** In `scripts/build-rootfs.sh`, add this line under the line with `build/hello`:

```bash
cp build/countdown build/rootfs/bin/countdown
```

Build and start:

```bash
bash scripts/build-iso.sh
```

```bash
bash scripts/run.sh live
```

Type `countdown` in Mehmet OS. **You should see** it count from 5 to 1, and then `Lift-off!`.

You just did what every Linux distribution does: you compiled a program and put it in the system.

---

## Step 11 (optional): Use Rust or Go instead of C

Mehmet OS does not care which language you used. The kernel runs any program that brings everything with it (**static**). So Rust and Go work too:

| | C | Rust | Go |
|---|---|---|---|
| Works on Mehmet OS | yes | yes | small programs yes, others need two more kernel options |
| Size of the countdown program | under 1 MB | 1.4 MB | 1.6 MB |
| Good for | `init`, and learning how Linux works | the same work as C, with more safety checks | tools, and later network programs |

**My advice:** keep `init` in C while you learn, because the system calls are easy to see there. Write your extra programs in the language you like.

### Rust

```bash
sudo apt install -y rustc
```

```bash
nano applications/countdown/countdown.rs
```

```rust
use std::{thread, time::Duration};

fn main() {
    for i in (1..=5).rev() {
        println!("{i} ...");
        thread::sleep(Duration::from_secs(1));
    }
    println!("Lift-off from Rust!");
}
```

In `scripts/build-iso.sh`, replace the `gcc` line of `countdown` with this one:

```bash
rustc -O -C target-feature=+crt-static -C strip=symbols -o build/countdown applications/countdown/countdown.rs
```

`+crt-static` does the same as `-static` for C. Build, start, and type `countdown`, as in step 10.

### Go

```bash
sudo apt install -y golang-go
```

```bash
nano applications/countdown/countdown.go
```

```go
package main

import (
	"fmt"
	"time"
)

func main() {
	for i := 5; i > 0; i-- {
		fmt.Println(i, "...")
		time.Sleep(time.Second)
	}
	fmt.Println("Lift-off from Go!")
}
```

In `scripts/build-iso.sh`, replace the line that compiles `countdown` with this one:

```bash
CGO_ENABLED=0 go build -ldflags="-s -w" -o build/countdown applications/countdown/countdown.go
```

`CGO_ENABLED=0` means "no C library", so the program is static.

**Go needs a bigger kernel.** Every Go program contains a small helper, the Go runtime. When a program sleeps, opens a file or uses the network, the runtime asks the kernel for two features that are switched off in ours. Without them, the program stops with `runtime: epollcreate failed`. So add these lines at the end of `linux-kernel-src/my.config`:

```text
# ---- for programs written in Go ----
CONFIG_EPOLL=y
CONFIG_EVENTFD=y
```

Then do step 3 again, from the command with `tinyconfig` to the last one. After that, build and start as always.

---

## If something goes wrong

| You see | What to do |
|---|---|
| `No such file or directory` | You are probably in another folder. Go back to `mehmet-linux/distros/mehmet-os` |
| `Missing file: build/vmlinuz` | The kernel is not there yet. Do the last command of step 3 |
| `ln: failed to create symbolic link ... File exists` | You did this before. Go on |
| `countdown: command not found` | A line of step 10 is missing. Check all three files, then build again |
| `runtime: epollcreate failed` | A Go program needs two more kernel options: see step 11 |
| `install: command not found` | You are in the installed system. Only the live system has the installer |
| `install: /dev/vdb: Device or resource busy` | `vdb` is the ISO. Type `install vda` |
| `Boot failed: not a bootable disk` | Nothing is installed on the virtual disk yet. Do step 6 |
| `Kernel panic ... Attempted to kill init!` | `init.c` ended. PID 1 must never end |
| `Failed to get "write" lock` | Mehmet OS is still running in another window. Type `poweroff` there |

**Start again with an empty disk:** `rm build/disk.img`, then do step 6.

## What next?

- **Improve Mehmet OS:** give it [partitions like Ubuntu](../tiny-linux/docs/10-disk-like-ubuntu.md), then a [splash screen](../tiny-linux/docs/11-splash-screen.md). These pages replace `init.c` and some other files, so keep a copy of your changes first.
- **Type every file yourself:** follow the [Tiny Linux guide](../tiny-linux/README.md). Mehmet OS was made with it.
- **Learn the details:** read the [Mehmet Linux lessons](../mehmet-linux/docs/00-setup.md).
- **See the plan:** [TODO.md](../../TODO.md).
