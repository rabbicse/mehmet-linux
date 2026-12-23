# Lesson 3: A real Linux kernel, built from scratch

**Goal:** compile the Linux kernel from an almost empty configuration, write the first program it runs (`/init`, in C), and boot both with GRUB from a bootable image.

**Sources:** [`kernel/mehmet.config`](../kernel/mehmet.config) (kernel options), [`applications/init/init.c`](../applications/init/init.c) (PID 1), [`applications/hello/hello.c`](../applications/hello/hello.c) (a second program), [`rootfs/initramfs.list`](../rootfs/initramfs.list) (files of the system), [`iso/grub.cfg`](../iso/grub.cfg) (boot menu)

**Time:** about 2 hours, including about 10 minutes of kernel compiling.

**You need from lesson 2:** a bootloader loads code from disk and switches the CPU to 64-bit. From now on, GRUB does that job for us.

---

## Concepts

### 1. What is a kernel, and what is a program?

```mermaid
flowchart TB
    U["Programs (user space): /init, /bin/hello<br/>can NOT touch hardware directly"]
    S["System calls: open, read, write, fork, execve, mount, reboot …<br/>the only door between the two"]
    K["Linux kernel (kernel space)<br/>scheduler · memory manager · filesystems · drivers"]
    H["Hardware: CPU · RAM · serial chip 0x3F8 · VGA 0xB8000 · disks"]
    U --> S --> K --> H
```

In lessons 1–2, *our* code talked to the hardware directly. From now on, the **kernel** owns the hardware. Normal programs run in **user space**: if they want anything (print text, read a file, start a program) they ask the kernel with a **system call**. That separation is the central idea of an operating system: one buggy program can no longer crash the machine.

### 2. The four pieces we build

```mermaid
flowchart LR
    subgraph IMG["mehmet-linux.iso"]
        G["GRUB<br/>boot/grub/"]
        K["vmlinuz<br/>(the kernel, ~1.4 MB)"]
        R["initramfs.cpio.gz<br/>/init, /bin/hello, /etc/…"]
    end
    G -->|loads into RAM| K
    G -->|loads into RAM| R
    K -->|unpacks into a RAM filesystem, runs| I["/init = process 1"]
    R -.contains.-> I
```

| Piece | What it is | Who makes it |
|-------|------------|--------------|
| **bzImage / vmlinuz** | The compressed kernel. "bz" = big zImage, nothing to do with bzip2 | `make kernel` |
| **initramfs** | A **cpio** archive (like a zip file) that the kernel unpacks into RAM. It becomes the first **root filesystem** `/` | `make initramfs` |
| **/init** | The first user-space program. The kernel runs it as **process ID 1** (PID 1). Every other process descends from it | our `init.c` |
| **GRUB** | The bootloader. Does what lesson 2 did, plus: reads files from a filesystem, loads the kernel and initramfs, passes a **command line** to the kernel | `grub-mkrescue` |

### 3. Kernel configuration: start from nothing

Linux has about 20,000 options (drivers, filesystems, features). Ubuntu's kernel turns on thousands. We start from **`tinyconfig`**, the smallest kernel that compiles. It can't print, can't run programs, can't read files. Then we turn on only what we need, one reason per line, in [`kernel/mehmet.config`](../kernel/mehmet.config):

```mermaid
flowchart LR
    T["tinyconfig<br/>(can't do anything)"] --> A["+ 64BIT<br/>long mode"]
    A --> B["+ PRINTK, TTY,<br/>SERIAL_8250, VGA_CONSOLE<br/>(can talk)"]
    B --> C["+ BINFMT_ELF<br/>(can run programs)"]
    C --> D["+ BLK_DEV_INITRD<br/>(can use an initramfs)"]
    D --> E["+ PROC_FS, SYSFS,<br/>DEVTMPFS<br/>(can describe itself)"]
    E --> F["+ ACPI, INPUT_EVDEV<br/>(can power off)"]
```

### 4. Processes: fork and execve

Every program on Linux is started in two steps, and you will write them yourself:

1. **`fork()`**: the kernel makes an exact copy of the running process. Now there are two: the **parent** (gets the child's PID) and the **child** (gets 0).
2. **`execve(path)`**: the child replaces its own code with the program at `path`.

This is how a shell runs every command you type. When the child ends, the parent collects its **exit status** with **`waitpid()`**.

### 5. PID 1 is special

- It is the first process and the ancestor of all others.
- It must **never exit**: if it does, the kernel stops with `Kernel panic - Attempted to kill init!`.
- Shutting down is its job. Linux never switches off on its own: a program must call the **`reboot()` system call**. On Ubuntu, systemd is PID 1 and does this; here, it is our `init`.

---

## Steps

### Step 1: Download the kernel source (once, ~150 MB)

**Do:**

```
make kernel-source
```

**You should see:**

```
>> downloading https://cdn.kernel.org/pub/linux/kernel/v7.x/linux-7.3.9.tar.xz
>> verifying checksum against kernel.org sha256sums.asc
sources/linux-7.3.9.tar.xz: OK
>> unpacking (slow on NTFS, be patient)
>> kernel source ready: sources/linux-7.3.9
```

**What happened:** [`scripts/get-kernel.sh`](../scripts/get-kernel.sh) downloaded the official source code, checked its **SHA-256 checksum** against the list published by kernel.org (so you know the file is complete and unchanged), and unpacked it into `sources/`. We never edit these files; the version is pinned in the Makefile (`KVER`).

**If it goes wrong:** `FAILED` checksum → the download was cut. Delete `sources/linux-7.3.9.tar.xz` and run the step again.

### Step 2: Configure the kernel

**Do:**

```
make kernel-config
```

**You should see:** many lines, ending in `OK: kernel configured -> .../build/kernel/.config`

**What happened:** three commands ran (see the `kernel-config` target in the Makefile):

1. `make tinyconfig` wrote the smallest possible configuration to `build/kernel/.config`.
2. `merge_config.sh` added our lines from `kernel/mehmet.config` on top.
3. `make olddefconfig` filled in every option that depends on ours with its default.

The kernel is built **out-of-tree** (`O=build/kernel`): all generated files go to `build/`, and `sources/` stays clean.

Count the features that are on:

```
grep -c '=y' build/kernel/.config
```

About 600. For comparison, Ubuntu's kernel: `grep -c '=y' /boot/config-$(uname -r)` gives about 3,300, plus about 6,700 more as loadable modules (`=m`).

### Step 3: Compile the kernel

**Do:**

```
make kernel
```

**You should see:** lines like `CC kernel/fork.o` scrolling for a few minutes, ending with:

```
Kernel: arch/x86/boot/bzImage is ready  (#1)
OK: kernel built -> .../build/kernel/arch/x86/boot/bzImage
```

**What happened:** `gcc` compiled every C file whose option is on (using all CPU cores, `-j`), linked them into one big program called `vmlinux`, compressed it and put a small boot header in front: `bzImage`.

```
ls -lh build/kernel/arch/x86/boot/bzImage
```

About 1.4 MB (1.8 MB after lesson 4 adds disk drivers). Ubuntu's kernel is around 15 MB, plus hundreds of MB of modules.

**If it goes wrong:** a missing tool (`bison`, `flex`, `bc`, `libelf`) → install the packages from [lesson 0](00-setup.md).

### Step 4: Read `/init`

**Do:** open [`applications/init/init.c`](../applications/init/init.c). Start with `main()` at the bottom of the file.

**What happened:** `main()` runs these steps in order:

| # | Code | What it does | System calls used |
|---|------|--------------|-------------------|
| 1 | `mount("proc", "/proc", ...)` and the same for `/sys`, `/dev` | Mounts the kernel's **virtual filesystems**: files that are not on any disk, but generated by the kernel when you read them. `/proc/cpuinfo` = CPU info, `/dev/tty0` = the screen | `mkdir`, `mount` |
| 2 | `open_consoles()`, `sethostname()` | Opens the screen (`/dev/tty0`) and the serial port (`/dev/ttyS0`), sets the computer's name from `/etc/hostname` | `open`, `sethostname` |
| 3 | `show_info()` | Clears the screen, draws the big **MEHMET LINUX** banner and the system information | `uname`, `sysinfo`, `read` |
| 4 | `run_program("/bin/hello")` | Starts a second program as a new process (see step 5 below) | `pipe`, `fork`, `execve`, `waitpid` |
| 5 | `sigaction(SIGINT…)`, `reboot(RB_DISABLE_CAD)`, `open_power_button()` | Prepares Ctrl+Alt+Del and the power button | `sigaction`, `reboot`, `open` |
| 6 | `for (;;) { poll(...) ... }` | The shell: wait for a line from any console, run the command, print the prompt again. Forever: PID 1 must never exit | `poll`, `read` |

`say()` is our `printf` that writes to every console at once.

### Step 5: Read `/bin/hello` and how init starts it

**Do:** open [`applications/hello/hello.c`](../applications/hello/hello.c) (a few lines), then the function `run_program()` in `init.c`.

**What happened:** this is fork + execve from concept 4, in real code:

```mermaid
sequenceDiagram
    participant I as /init (PID 1)
    participant K as Kernel
    participant H as /bin/hello
    I->>K: pipe()  (a channel for hello's output)
    I->>K: fork()  (copy myself)
    K-->>H: new process, e.g. PID 22, still running init's code
    H->>K: dup2(): my output goes into the pipe
    H->>K: execve("/bin/hello")  (replace my code with hello)
    H->>K: write("Welcome to Mehmet's World!")  → into the pipe
    I->>I: read the pipe, copy text to screen + serial
    H->>K: exit(0)
    I->>K: waitpid()  → "exited with status 0"
```

`hello` prints its own PID (`getpid()`) and its parent's PID (`getppid()`): the parent is 1, which is `/init`.

### Step 6: Build `/init`, `/bin/hello` and the initramfs

**Do:**

```
make initramfs
```

**You should see:** `OK: initramfs -> build/initramfs.cpio.gz`

**What happened:**

1. `gcc -static` compiled `init.c` and `hello.c`. **Static** means the C library is copied *into* the program, so it needs no other files to run. Our system has no `/lib` folder.
2. The kernel's own tool `gen_init_cpio` read [`rootfs/initramfs.list`](../rootfs/initramfs.list), a list of every file, folder and device to put in the archive, and `gzip` compressed it.

See what's inside:

```
zcat build/initramfs.cpio.gz | cpio -itv
```

```
drwxr-xr-x   2 root  root      0  dev
crw-------   1 root  root   5, 1  dev/console
dr-xr-xr-x   2 root  root      0  proc
dr-xr-xr-x   2 root  root      0  sys
drwxr-xr-x   2 root  root      0  bin
drwxr-xr-x   2 root  root      0  etc
-rwxr-xr-x   1 root  root 989328  init
-rwxr-xr-x   1 root  root 817000  bin/hello
-rw-r--r--   1 root  root    206  etc/os-release
-rw-r--r--   1 root  root     13  etc/hostname
```

This is the **whole** operating system's file tree. `/dev/console` is a **device node** (a character device with number 5,1): the kernel opens it to give `/init` its first input and output. Normally creating it needs `sudo mknod`; `gen_init_cpio` writes it directly into the archive, so no root is needed.

### Step 7: Build the bootable image

**Do:**

```
make iso
```

**You should see:** `OK: bootable ISO -> build/mehmet-linux.iso`

**What happened:** the Makefile copied everything into a folder `build/isoroot/`:

```
build/isoroot/boot/
├── vmlinuz                 the kernel
├── initramfs.cpio.gz       the file tree
└── grub/
    ├── grub.cfg            the boot menu (from iso/grub.cfg)
    ├── fonts/unicode.pf2   a font for the graphical menu
    └── themes/mehmet/      splash picture + menu layout (lesson 4)
```

and `grub-mkrescue` turned that folder into one bootable file, with GRUB installed in it. Open [`iso/grub.cfg`](../iso/grub.cfg): each `menuentry` says which kernel to load (`linux`), with which **command line** (`console=… quiet`), and which initramfs (`initrd`).

**If it goes wrong:** `make: Nothing to be done for 'iso'` is **not** an error: the image is already up to date with your source files. To force a rebuild, change a file (or run `touch applications/init/init.c`) and run `make iso` again.

### Step 8: Boot it

**Do:**

```
make lesson3
```

**You should see:**

1. For 5 seconds, the graphical GRUB menu with the Mehmet Linux splash screen (explained in [lesson 4](04-install-disk.md)). The first entry is *Mehmet Linux 0.1 (live, runs from RAM)*.
2. Then the kernel starts. Because of `quiet` it prints almost nothing, and `/init` draws:

```
█   █ █████ █   █ █   █ █████ █████    █     ███ █   █ █   █ █   █
██ ██ █     █   █ ██ ██ █       █      █      █  ██  █ █   █  █ █
█ █ █ ████  █████ █ █ █ ████    █      █      █  █ █ █ █   █   █
█   █ █     █   █ █   █ █       █      █      █  █  ██ █   █  █ █
█   █ █████ █   █ █   █ █████   █      █████ ███ █   █  ███  █   █
root@mehmet-linux  -  Welcome to Mehmet Linux!
OS        Mehmet Linux 0.1 (Learning Edition)
Kernel    Linux 7.3.9-mehmet            Arch      x86_64
Build     #3 PREEMPT Wed Dec 16 16:39:22 +06 2026
Compiler  gcc (Ubuntu 15.2.0-16ubuntu1) 15.2.0
Init      /init, PID 1 (our C program)  Shell     mehmet# (built into /init)
Uptime    0 min 1 s                     Memory    4 MiB used / 246 MiB
CPU       QEMU Virtual CPU version 2.5+ (x1)
Processes 21                            Mounts    / /proc /sys /dev
Root      RAM (live system, nothing is saved). Type: install
Boot args BOOT_IMAGE=/boot/vmlinuz console=tty0 console=ttyS0,115200 quiet

Welcome to Mehmet's World!
I am Mehmet
Process ID 22.
Process 1 => that is /init.
[init] /bin/hello (PID 22) exited with status 0

Type help for commands.
mehmet#
```

**What happened:** the full chain, from power-on to your prompt:

```mermaid
sequenceDiagram
    participant FW as BIOS (SeaBIOS)
    participant G as GRUB
    participant K as Linux kernel
    participant I as /init (PID 1)
    FW->>G: load GRUB from sector 0, jump (like lesson 1)
    G->>G: read grub.cfg, show the menu
    G->>K: load vmlinuz + initramfs into RAM, pass the command line
    K->>K: decompress itself, 64-bit + paging (like lesson 2)
    K->>K: start memory manager, interrupts, scheduler
    K->>K: start drivers: serial 8250, VGA console, keyboard, ACPI
    K->>K: unpack initramfs into a RAM filesystem "/"
    K->>I: run /init as PID 1
    I->>K: mount /proc /sys /dev, uname(), sysinfo() …
    I->>I: banner + info, run /bin/hello, wait for commands
```

Every value on the info screen comes from the kernel:

| Line | Where it comes from |
|------|---------------------|
| Banner | a tiny pixel font in `init.c` (`font[]`): each `#` is printed as the block character `█` |
| OS | `/etc/os-release`, the identity file every Linux distribution has ([`rootfs/etc/os-release`](../rootfs/etc/os-release)) |
| root@mehmet-linux | `/etc/hostname` → `sethostname()` system call |
| Kernel `7.3.9-mehmet` | `uname()` system call. `-mehmet` comes from `CONFIG_LOCALVERSION` |
| Build, Compiler | `/proc/version`. The `make kernel` target sets the builder name to `mehmet@mehmet-linux` |
| Uptime, Memory, Processes | `sysinfo()` system call |
| CPU | `/proc/cpuinfo` |
| Mounts, Boot args | `/proc/mounts`, `/proc/cmdline` (what GRUB passed) |
| Root | `statfs("/")`: a RAM filesystem now; ext4 on a disk after [lesson 4](04-install-disk.md) |

Colours and clearing the screen are **ANSI escape codes**: byte sequences such as `ESC [ 2 J` that the console driver treats as commands instead of text.

Other ways to boot:

```
make lesson3-term
```

Runs inside the terminal, without a window. Exit with `Ctrl+A`, then `X`.

```
make lesson3-direct
```

Skips GRUB: QEMU loads the kernel itself. This is the fastest way to test kernel changes.

### Step 9: Use the shell

**Do:** click in the QEMU window (or use the terminal) and type each command, pressing Enter after each one:

```
help
```

```
info
```

```
dmesg
```

```
reboot
```

**What happened:**

| Command | What `init` does |
|---------|------------------|
| `help` | lists the commands |
| `info` | the banner and information screen again |
| `hello` | runs `/bin/hello` again: notice it gets a new PID each time |
| `dmesg` | the kernel's message log, including messages hidden by `quiet` (system call `klogctl`) |
| `clear` | clears the screen |
| `reboot` | calls `reboot(RB_AUTOBOOT)`: the machine restarts at the GRUB menu |
| `poweroff` | calls `reboot(RB_POWER_OFF)`: the kernel uses **ACPI** to switch the machine off; the window closes |

Two more ways to stop the machine, both handled by `init`:

| You do | What happens |
|--------|--------------|
| press **Ctrl+Alt+Del** (in virt-manager: *Send Key* menu) | `init` called `reboot(RB_DISABLE_CAD)` at start, so instead of rebooting instantly the kernel sends `init` the signal `SIGINT`, and `init` reboots cleanly |
| click **Shut Down** in virt-manager | the virtual ACPI power button → kernel input device `/dev/input/eventN` → `init` reads the key `KEY_POWER` → powers off |

Power off needs these kernel options (bottom of `kernel/mehmet.config`): `PCI`, `ACPI`, `ACPI_BUTTON`, `INPUT_EVDEV`. Without ACPI, the kernel can only halt the CPU and the window stays open.

### Step 10: Run it in a virtual machine manager

The image `build/mehmet-linux.iso` boots with **BIOS (legacy) firmware only**, not UEFI yet.

#### "ISO" does not mean CD

CDs are obsolete, but the ISO *file format* is still how almost every Linux distribution ships. `grub-mkrescue` makes a **hybrid image**: the same file contains two boot structures, so it boots as a CD, a hard disk *or* a USB stick:

```
 mehmet-linux.iso (7.6 MB)
 ┌───────────────┬──────────────────────────────────────────────────┐
 │ sector 0: MBR │ ISO-9660 filesystem: /boot/vmlinuz,              │
 │ partition     │ /boot/initramfs.cpio.gz, /boot/grub/...          │
 │ table + GRUB  │ + El Torito boot record (used when it is a CD)   │
 │ boot code     │                                                  │
 └───────────────┴──────────────────────────────────────────────────┘
   ↑ used when it is a disk / USB stick   ↑ used when it is a CD
```

See its partition table: `fdisk -l build/mehmet-linux.iso`. `make lesson3` attaches it as a read-only **virtio** disk (the modern virtual disk type), so no CD drive is involved.

- **virt-manager** (graphical, uses KVM). Install once:
  ```
  sudo apt install -y virt-manager libvirt-daemon-system
  ```
  ```
  sudo usermod -aG libvirt $USER
  ```
  then log out and back in. After that:
  ```
  make vm
  ```
  creates and starts the VM `mehmet-linux`. `make vm-open` shows its screen, `make vm-delete` removes it.

  Don't use virt-manager's *New VM* wizard for this image: it treats the ISO as an *installer* and removes it after the first boot, so the next `reboot` ends in "No bootable device". `make vm` creates the VM in *import* mode, with the image as a permanent disk.
- **VMware:** `make vmware` creates `build/vmware/mehmet-linux.vmx` (BIOS firmware, image attached) and opens it. Boot output also goes to `build/vmware/serial.log`.
- **VirtualBox / others:** new VM, type *Linux / Other Linux (64-bit)*, 256 MB RAM, no disk, the ISO as optical drive, **EFI disabled**.

### Step 11: Test it

**Do:**

```
make test
```

**You should see**, in addition to the lesson 1–2 lines:

```
PASS: "Welcome to Mehmet's World!"
PASS: "Welcome to Mehmet's World!"
PASS: "poweroff" switched the machine off
```

**What happened:** the image was booted as a virtio disk, then as a USB stick, and in both cases the serial output had to contain hello's message. Then [`scripts/test-poweroff.sh`](../scripts/test-poweroff.sh) typed `poweroff` into the serial port and passed only if QEMU really exited.

---

## Two consoles, one /dev/console

GRUB passes `console=tty0 console=ttyS0,115200`. The kernel prints its own messages to **every** console listed, but `/dev/console`, the standard output of `/init`, is only the **last** one: the serial port. That is why `init.c` opens `/dev/tty0` (screen) and `/dev/ttyS0` (serial) itself and writes every message to both. Try swapping the two `console=` options in `iso/grub.cfg` and compare.

## Checkpoint

<details><summary>1. What is the difference between the kernel and <code>/init</code>?</summary>

The kernel runs in kernel space and owns the hardware. `/init` is a normal user-space program; it can only ask the kernel for things through system calls.
</details>

<details><summary>2. Why is <code>/init</code> compiled with <code>-static</code>?</summary>

A normal program needs the C library files in `/lib` at run time. Our system has no `/lib`, so the library is copied into the program itself.
</details>

<details><summary>3. What does <code>fork()</code> return, and to whom?</summary>

It returns twice: in the parent it returns the child's PID, in the child it returns 0. That is how the code knows which copy it is.
</details>

<details><summary>4. Where is the root filesystem <code>/</code> stored while the system runs?</summary>

In RAM. The kernel unpacked the initramfs archive into a RAM filesystem. Nothing is written to any disk; after power off, changes are gone.
</details>

<details><summary>5. Why does typing <code>poweroff</code> need ACPI in the kernel?</summary>

Switching the power off is a hardware operation. On a PC, the firmware interface for it is ACPI. Without the ACPI driver, the kernel can only stop the CPU.
</details>

## Exercises

1. Comment out `CONFIG_SERIAL_8250_CONSOLE=y`, then run `make kernel-config kernel iso lesson3`. What disappears from the terminal?
2. In `init.c`, let `main()` `return 0` right after `run_program`. Rebuild with `make iso`. What does the kernel print? (Hint: `Attempted to kill init!`)
3. Choose the second GRUB entry (verbose). How many more messages appear? Compare with `dmesg`.
4. Add a shell command `version` that prints `/proc/version`. (Look at how `dmesg` is added in `run_command()`.)
5. Remove `CONFIG_ACPI=y`, rebuild, and type `poweroff`. What happens instead?
6. Add letters to the `font[]` table in `init.c` and print your own name in the banner.

**Next:** [Lesson 4: install on a disk partition, splash screen and live USB](04-install-disk.md)
