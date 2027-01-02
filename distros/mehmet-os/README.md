# Mehmet OS: step-by-step guide for beginners

**Goal:** build Mehmet OS on your own PC, start it, install it on a (virtual) hard disk, and then add your own program to it.

Mehmet OS is a very small Linux system, built by hand. It has the real Linux kernel, and one small C program that does the rest.

It has partitions and users like Ubuntu, and a start screen that shows what the system is doing:

![The start screen of Mehmet OS](docs/images/splash.gif)

Want to build a smaller system one file at a time? See [Linux by Hand](../linux-by-hand/README.md), the code of six articles.

## A quick look

<table>
<tr>
<td width="50%" align="center" valign="top"><img src="docs/images/menu.png" alt="The menu of the ISO"><br><sub>The menu of the ISO</sub></td>
<td width="50%" align="center" valign="top"><img src="docs/images/splash-boot.png" alt="The start screen"><br><sub>The start screen</sub></td>
</tr>
<tr>
<td width="50%" align="center" valign="top"><img src="docs/images/install.png" alt="The installer"><br><sub>The installer</sub></td>
<td width="50%" align="center" valign="top"><img src="docs/images/help.png" alt="The commands"><br><sub>The commands</sub></td>
</tr>
</table>

**The system in one picture:**

```mermaid
flowchart TB
    SRC["programs, kernel options, GRUB menus, themes"] -- "scripts/" --> FS["one folder: build/rootfs"]
    FS --> SQ["system.squashfs<br/>live system"]
    FS --> IMG["rootfs.img<br/>for the hard disk"]
    SQ --> ISO[("mehmet-os-amd64.iso")]
    IMG --> ISO
    ISO -->|"try it"| LIVE["runs in memory,<br/>changes are lost"]
    ISO -->|"install"| DISK[("disk: grub, boot, swap, root<br/>changes stay")]
```

**You need:** Ubuntu, a 64-bit PC, about 5 GB of free space, and basic terminal commands (`cd`, `ls`). To understand the code, some C helps.

**Time:** about 45 minutes. A part of that is waiting.

**Is it safe?** Yes. Everything runs in **QEMU**, a program that pretends to be a whole PC. Its hard disk is an ordinary file, so nothing on your real disk can be erased.

(On Windows, Ubuntu in WSL is an option. The commands are the same, but do step 2 in your Ubuntu home folder: type `cd ~` first. In a Windows folder such as `/mnt/c` or `/mnt/d`, step 3 is slow, and some files of the kernel have names that Windows cannot keep apart.)

## The steps

1. [Install the tools](#step-1-install-the-tools)
2. [Get the project](#step-2-get-the-project)
3. [Build the kernel](#step-3-build-the-kernel)
4. [Build Mehmet OS](#step-4-build-mehmet-os)
5. [Try it](#step-5-try-it)
6. [Install it on a hard disk](#step-6-install-it-on-a-hard-disk)
7. [Check that your files stay](#step-7-check-that-your-files-stay)
8. [Understand what you built](#step-8-understand-what-you-built)
9. [Make it your own](#step-9-make-it-your-own)
10. [Add your own program](#step-10-add-your-own-program)
11. [Optional: use Rust or Go instead of C](#step-11-optional-use-rust-or-go-instead-of-c)

Every step tells you what to type and what you should see. If you see something else, look at [If something goes wrong](#if-something-goes-wrong).

## Nine words to know first

| Word | Meaning |
|---|---|
| **Kernel** | The core of the system. It controls the memory, the disks, the keyboard and the screen |
| **Bootloader** | The program that loads the kernel when a PC starts. We use **GRUB**, like Ubuntu |
| **init** | The first program that the kernel starts. It is process number 1 (**PID 1**) |
| **root** | The user who may do everything. Also called the administrator |
| **ISO** | One file with everything in it, to start a PC from. Ubuntu is downloaded as an ISO too |
| **Live system** | A system that runs without installing it. It changes nothing on the PC, and your files are lost when you switch off |
| **Partition** | A part of a hard disk. Mehmet OS makes four of them |
| **Swap** | Extra space on the disk for when the memory is full |
| **Splash screen** | The picture that you see while a system starts |

More words: [glossary](../mehmet-linux/docs/GLOSSARY.md).

---

## Step 1: Install the tools

```bash
sudo apt install -y git build-essential nasm qemu-system-x86 grub-common grub-pc-bin xorriso mtools bc bison flex libssl-dev libelf-dev cpio curl e2fsprogs fdisk imagemagick fonts-dejavu-core fonts-noto-core pango1.0-tools fakeroot squashfs-tools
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

Compile it. This takes a few minutes:

```bash
bash scripts/build-kernel.sh
```

**You should see**, at the end: `Done!`

**What did it do?** Three things:

1. It started with a kernel where almost everything is switched **off**.
2. It switched **on** what Mehmet OS needs. That list is [my.config](linux-kernel-src/my.config).
3. It compiled the kernel and copied it to `build/vmlinuz`.

## Step 4: Build Mehmet OS

Build everything:

```bash
bash scripts/build-iso.sh
```

**You should see**, at the end: `All done! The ISO is build/mehmet-os-amd64.iso`. (`amd64` is the kind of CPU: 64-bit, from Intel or AMD. Ubuntu names its ISO files like this too.)

## Step 5: Try it

```bash
bash scripts/run.sh live
```

A window opens. **You should see** this menu:

![The menu of the ISO](docs/images/menu.png)

| Menu entry | What it does |
|---|---|
| **Try Mehmet OS** | starts the live system. It reads its files from the ISO |
| **Install Mehmet OS** | the same, but the installer starts by itself (step 6) |
| **Try ... from memory** | copies the system into memory first. Then you can take the ISO out |
| **Start Mehmet OS from the hard disk** | starts the system that you installed. You see this line only after [step 6](#step-6-install-it-on-a-hard-disk) |

Press Enter, or wait 5 seconds. The start screen comes, with a bar and messages, and then the prompt `mehmet$`. That is you: the normal user `mehmet`.

![The live system, after typing hello](docs/images/live.png)

Click in the window and type a command, then press Enter. Try these, one at a time:

| Type | What it does |
|---|---|
| `help` | shows all commands, and the programs in `/bin` |
| `info` | shows the kernel, the memory, who you are and where `/` is |
| `ls /bin` | shows the programs |
| `ls -al` | shows all files in the folder you are in, hidden ones too |
| `cd /bin`, then `pwd` | goes to another folder and shows where you are. `cd` alone goes home |
| `hello` | runs a program |
| `hello-go` | the same hello, written in Go |
| `hello-rust` | the same hello, written in Rust |
| `hello-py` | the same hello, written in Python |
| `python3` | a Python prompt. Type `exit()` to leave |
| `cat /proc/cpuinfo` | shows what the kernel knows about the CPU |
| `poweroff` | switches the virtual PC off |

This is what `help` shows:

![The commands, in groups](docs/images/help.png)

Look at the line `Root`. It says `live system`: nothing is installed, and everything you write is only in memory.

**The mouse is stuck in the window?** Press Ctrl+Alt+G.

## Step 6: Install it on a hard disk

Start the ISO again. An empty virtual hard disk is already connected. It is a file, `build/disk.img`:

```bash
bash scripts/run.sh live
```

In the menu, press the arrow key **down** once and then Enter: **Install Mehmet OS on a hard disk**.

After the start screen, the installer shows your disks. Here there is only one, the virtual hard disk `vda`. Type its name:

```text
vda
```

It asks again, because it will erase everything on that disk. Type:

```text
yes
```

**You should see** six lines with numbers, and then `Done!`:

![The installer asks, and then makes four partitions](docs/images/install.png)

The ISO itself is never in the list, so you cannot erase it by mistake.

The installer cut the disk into four partitions, like Ubuntu can do it:

| Partition | Size | What is in it |
|---|---|---|
| `grub` | 1 MiB | the second half of GRUB. The first half is in the very first sector of the disk |
| `boot` | 64 MiB | the kernel and GRUB's menu. You see it as the folder `/boot` |
| `swap` | 128 MiB | no files, only extra space for the memory |
| `root` | the rest | everything else. You see it as `/` |

**You can also start the installer from the prompt.** Only root may do it, so type `su` first, and then `install`.

**Why not one big partition?** One would work too. But this way, a full `/` cannot damage the files that start the system.

Switch it off:

```text
poweroff
```

## Step 7: Check that your files stay

Start from the hard disk, without the ISO:

```bash
bash scripts/run.sh disk
```

First the screen is blue and says `Loading Mehmet OS ...`: GRUB is loading the kernel. Then **you should see** these messages, one after the other:

| Message | What happens |
|---|---|
| `Started Linux 7.4.0-mylinux` | the kernel runs, and it started your `init` |
| `Mounting /boot` | the partition `boot` becomes the folder `/boot` |
| `Switching on swap` | the kernel may use the partition `swap` |
| `Starting the prompt`, `Welcome!` | ready |

Look at your partitions:

```text
disks
```

![The four partitions, seen from inside](docs/images/disk.png)

The line `Root` now says `hard disk (ext4), files are kept`. Test it. Write a file, then switch off:

```text
write /home/mehmet/note.txt this file stays
```

```text
poweroff
```

Start it again with the same command, `bash scripts/run.sh disk`, and read your file:

```text
cat /home/mehmet/note.txt
```

**You should see** `this file stays`. You have an operating system that installs itself and keeps your files.

### Try to break it

You are `mehmet`, a normal user. Try to destroy a program:

```text
write /bin/hello broken
```

**You should see** `write: /bin/hello: Permission denied`. The kernel protects the system from your mistakes.

There are two users, like on Ubuntu:

| | `mehmet` | `root` |
|---|---|---|
| Prompt | `mehmet$` | `root#` |
| May change | only files in `/home/mehmet` | everything |
| Use it for | normal work | installing |
| How to get there | at the start, or with `exit` | `su` |

**A `#` in the prompt means: be careful, you are root.** Ubuntu does the same.

Ubuntu asks for your password before you may do the work of root. Mehmet OS does not have passwords yet. So it protects you from mistakes, but not from other people.

---

## Step 8: Understand what you built

This is what happens when it starts:

```mermaid
flowchart LR
    B["BIOS<br/>finds a disk"] --> G["GRUB<br/>shows the menu"] --> K["Kernel<br/>controls the PC"] --> I["/init<br/>your program"] --> P["mehmet$<br/>prompt"]
```

Each of these pieces comes from a file in this folder. A good order to read them:

| Read | It is | Look for |
|---|---|---|
| [hello.c](applications/hello/hello.c) | a small program | the simplest program in the system |
| [init.c](applications/init/init.c) | PID 1 **and** the prompt | start at `main()`, at the bottom, and read up |
| [live.c](applications/live/live.c) | the first step of the live system | the picture of the three layers, at the top |
| [initramfs.list](rootfs/initramfs.list) | the files for that first step | one line for each file |
| [grub.cfg](iso/grub.cfg) | the menu of the ISO | `linux` loads the kernel, `initrd` loads the files |
| [install.c](applications/installer/install.c) | the installer | the numbered messages: they are the steps. `set_part` makes a partition |
| [fstab](rootfs/fstab) | the list of partitions to use at the start | one line for each partition |
| [splash.c](applications/splash/splash.c) | the start screen | start at `main()`, at the bottom |
| [installed.cfg](iso/installed.cfg) | the menu of the installed system | `root=` says which partition is `/` |
| [build-rootfs.sh](scripts/build-rootfs.sh) | puts the files of the system together and packs them, for the ISO and for the hard disk | which files it copies |

**The live system and the installed system have the same files.** This is the most important idea here. `scripts/build-rootfs.sh` puts all files in one folder, and packs this folder twice:

| | Live system | Installed system |
|---|---|---|
| Starts from | the ISO | the hard disk |
| The files are in | `system.squashfs`, one packed file on the ISO | the partitions `root` and `boot` |
| What you change goes | to memory | to the disk |
| After power off | lost | kept |

**How can you write files, when nobody can change the ISO?** With layers, like on the live system of Ubuntu:

```mermaid
flowchart TB
    O["<b>/</b> &nbsp; what you see (overlay)"] --> T["your changes, in memory (tmpfs)"]
    O --> S["the packed system on the ISO, only for reading (squashfs)"]
```

You read a file: the kernel looks in the upper layer first, then in the lower one. You write a file: it always goes to the upper layer. The program that builds these layers is [live.c](applications/live/live.c). It runs before `init`, and it does four things:

1. It looks at every disk until it finds the ISO.
2. It puts the layers together.
3. It adds the installer, and removes `/etc/fstab`, so that your hard disk is not used. Both only in the upper layer.
4. It makes the result the new `/`, and starts `init`.

**See the layers yourself.** In the live system, become root with `su`, and destroy a program on purpose:

```text
write /bin/hello broken
```

Now `hello` does not work any more. But only the layer in memory has changed. Type `reboot`, start the live system again, and `hello` is back.

**How does the start screen know what happens?** `init` does the work and `splash` draws. Between them is a **pipe**: what one program writes, the other one can read. In `init.c` it looks like this:

```c
say(percent, start ? "Mounting" : "Unmounting", where);
```

So the messages are real. Each one stays for at least half a second, because the work itself is too fast to read. More about this: [partitions](../tiny-linux/docs/10-disk-like-ubuntu.md) and [splash screen](../tiny-linux/docs/11-splash-screen.md).

**Who protects the system?** The kernel does. Every process has a user number, and every file has an owner. Root is number 0. `init` starts as root, and gives up its rights before you can type:

```c
if (!root && (setgroups(0, NULL) || setgid(USER_ID) || setuid(USER_ID))) {
```

After `setuid()` there is no way back for this process. So another process stays root and waits. When you type `su` or `poweroff`, the shell ends and tells the waiting process what you want. Look for `session()` in `init.c`.

**What about [boot.asm](bootloader/boot.asm)?** It is not a part of the system. It is an exercise that shows what happens *before* an operating system: a program of 512 bytes that the BIOS starts directly. Try it:

```bash
nasm -f bin bootloader/boot.asm -o build/boot.bin
```

```bash
qemu-system-x86_64 -drive format=raw,file=build/boot.bin
```

## Step 9: Make it your own

### Change the name of the user

Open `init.c`:

```bash
nano applications/init/init.c
```

Find this line, near the top:

```c
#define USER     "mehmet"       /* the normal user. Change it to your name! */
```

Change `mehmet` to your own name, for example `sara`. Use small letters and no spaces. Save with Ctrl+O and Enter, and leave with Ctrl+X. Then build and start:

```bash
bash scripts/build-iso.sh
```

```bash
bash scripts/run.sh live
```

**You should see** your own prompt, `sara$`. Your home folder is now `/home/sara`. The kernel was not compiled again, so this took only seconds.

The system on the hard disk still has the old name. To update it, do [step 6](#step-6-install-it-on-a-hard-disk) again. That erases the files on the virtual disk.

### Change the start screen

Open `splash.c`:

```bash
nano applications/splash/splash.c
```

This line is near the top. Change the words between the quotes:

```c
#define TITLE   "MEHMET OS"
```

Use only English letters, numbers and signs: the title and the messages have no others.

**The two lines under the title** can be in any language. They are Bangla now. The first one is the name, "Mehmet OS". The second one is smaller and means "Open source, Linux, simple, free". You find them at the top of `scripts/make-pictures.sh`:

```bash
NAME="মেহমেত ওএস"
TAGLINE="ওপেন সোর্স  •  লিনাক্স  •  সহজ  •  স্বাধীন"
LINE_FONT="Noto Sans Bengali"
```

A line that is too long is made smaller, so that it fits.

For another language, choose a font that has its letters. For English, `DejaVu Sans` works.

**The sign in the ring:** it is not a letter from a font. The program draws a line from corner to corner. The corners are in `sign`, a bit lower in the file:

```c
static const float sign[][2] = {
    { -36,  36 },               /* M: start at the bottom left */
    { -36, -34 },
    {   0,  12 },
    {  36, -34 },
    {  36,  36 },
};
```

The first number goes from left to right, the second one from top to bottom, and `0, 0` is the middle. Delete the third line and the last two, put `{  36,  36 },` and `{  36, -34 },` there, and you have an **N**.

**The colours** come from a theme. There are five: `blue` (the usual one), `green`, `purple`, `sunset` and `graphite`. Give the name when you build:

```bash
bash scripts/build-iso.sh purple
```

Then install again (or try it with `bash scripts/run.sh live`): the system on the hard disk keeps its old colours until you do. Without a name, you get `blue`.

**Your own theme:** copy one of the files in `themes`, and change the colours. `30BA78` means red `30`, green `BA`, blue `78`. The name of the file is the name of the theme.

```bash
cp themes/blue.theme themes/mine.theme
```

```bash
nano themes/mine.theme
```

```bash
bash scripts/build-iso.sh mine
```

Two rules help to choose good colours. Use only a few colours that are close to each other, for example deep blue, light blue and cyan. And keep the background much darker than everything on it: then the text is easy to read on every screen.

The logo next to the information at the prompt is in `init.c`, in `info()`: it is made of block letters like `█` and `▄`.

**Your own picture behind it:** save any PNG picture as `iso/splash.png`. It is made a little darker, so that the white text is easy to read. To get the drawn one back, delete the file.

Build and start again, with the same two commands as above.

### Try other screens

The start screen fits every screen. `make-pictures.sh` draws one background for each shape (`SIZES`), and `splash.c` takes the closest one (`backs`). Without a size, `run.sh` takes 2560x1016 on a very wide monitor and 1280x800 on others. Add a size to see another one:

```bash
bash scripts/run.sh live 2560x1016
```

```bash
bash scripts/run.sh live 1920x1080
```

```bash
bash scripts/run.sh live 1024x768
```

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

Now tell the project about it, in two files.

**1. Compile it.** In `scripts/build-iso.sh`, add this line under the other `gcc` lines:

```bash
gcc -static -O2 -Wall -o build/countdown applications/countdown/countdown.c
```

`-static` puts the C library inside the program. Mehmet OS has no `/lib` folder, so a program must bring everything with it.

**2. Put it in the system.** In `scripts/build-rootfs.sh`, add this line under the line with `build/hello`:

```bash
cp build/countdown build/rootfs/bin/countdown
```

That is all: the live system and the installed system both get it.

Build and start:

```bash
bash scripts/build-iso.sh
```

```bash
bash scripts/run.sh live
```

Type `countdown` in Mehmet OS. **You should see** it count from 5 to 1, and then `Lift-off!`. Type `help` too: your program is in the list now.

You just did what every Linux distribution does: you compiled a program and put it in the system.

---

## Step 11 (optional): Use Rust or Go instead of C

Mehmet OS has the same hello program in C, Go, Rust and Python: see [applications/hello](applications/hello). [build-hello.sh](scripts/build-hello.sh) builds them, and [copy-python.sh](scripts/copy-python.sh) puts Python into the system. The build leaves out `hello-go` or `hello-rust` when the compiler is missing. To install both compilers:

```bash
sudo apt install -y golang-go rustc
```

Mehmet OS does not care which language you used. The kernel runs any program that brings everything with it (**static**). So Rust and Go work too:

| | C | Rust | Go |
|---|---|---|---|
| Works on Mehmet OS | yes | yes | yes |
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

**Go needs two kernel features,** `CONFIG_EPOLL` and `CONFIG_EVENTFD`. Every Go program contains a small helper, the Go runtime, which uses them. They are in [my.config](linux-kernel-src/my.config) already. If you see `runtime: epollcreate failed`, your kernel is an old one: do `bash scripts/build-kernel.sh`, then build and start as always.

---

## If something goes wrong

| You see | What to do |
|---|---|
| `No such file or directory` | You are probably in another folder. Go back to `mehmet-linux/distros/mehmet-os` |
| `The kernel is not compiled yet` | Do step 3 |
| `The source code of Linux is missing` | Do the first commands of step 3: download, unpack, short name |
| `The program convert is missing` | A tool is missing. Do step 1 again |
| `gen_init_cpio.c: No such file or directory` | The source code of Linux is missing. Do step 3 |
| The screen stays blue, and there is no prompt | The kernel is an old one, without graphics. Do `bash scripts/build-kernel.sh`, then steps 4 and 6 |
| `The live system cannot start`, and `/ro` or `/dev/loop0` | The kernel is an old one. Do `bash scripts/build-kernel.sh`, then step 4 |
| `The live system cannot start`, and `Looking for the ISO` | The kernel does not see the drive with the ISO. Choose **from memory** in the menu |
| `There is no hard disk` in the installer | No disk is connected. Start with `bash scripts/run.sh live`: it always connects one |
| `install: /dev/vda is too small` | The disk needs at least 300 MiB |
| `Swap` is `0 MiB` in the installed system | This is an old installation. Do step 6 again |
| `ln: failed to create symbolic link ... File exists` | You did this before. Go on |
| `countdown: command not found` | A line of step 10 is missing. Check both files, then build again |
| `runtime: epollcreate failed`, or `hello-py: Exec format error` | The kernel is an old one. Do `bash scripts/build-kernel.sh`, then build again |
| `hello-rust: command not found` | The Rust compiler is missing. Do `sudo apt install -y rustc`, then build again |
| `install: only root can do this` | Type `su`, then try again |
| `Permission denied` | You are the normal user. Write your files in `/home/mehmet`, or type `su` first |
| `install: command not found` | You are in the installed system. Only the live system has the installer |
| `install: /dev/vdb: Device or resource busy` | `vdb` is the ISO. Type `install` without a name to see the disks |
| `There is no system on the hard disk` | Nothing is installed on the virtual disk yet. Do step 6, until you see `Done!` |
| `Kernel panic ... Attempted to kill init!` | `init.c` ended. PID 1 must never end |
| `Failed to get "write" lock` | Mehmet OS is still running in another window. Type `poweroff` there |

**Start again with an empty disk:** `rm build/disk.img`, then do step 6.

## What next?

- **Type every file yourself:** follow the [Tiny Linux guide](../tiny-linux/README.md). Mehmet OS was made with it.
- **Learn the details:** read the [Mehmet Linux lessons](../mehmet-linux/docs/00-setup.md).
- **See the plan:** [TODO.md](../../TODO.md).
