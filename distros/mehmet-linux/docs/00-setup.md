# Lesson 0: Setup

**Goal:** install the tools, download the project and check that everything works, so the later lessons only teach OS ideas and never fight the tools.

**Time:** about 15 minutes.

---

## How to read these lessons

Every lesson uses the same pattern, so you always know where you are:

| Part | What it is |
|------|------------|
| **Goal** | One sentence: what works at the end of the lesson |
| **Concepts** | The ideas you need *before* typing anything. Read them first |
| **Steps** | Numbered. Each step has the four parts below |
| **Checkpoint** | Questions to test yourself. Answers are hidden: click to open them |
| **Exercises** | Small changes to the code. Breaking things on purpose is the fastest way to learn |

Each step looks like this:

> **Do:** the command to run. Every command is in its own box, so you can copy and paste it.
>
> **You should see:** the expected output. If yours matches, go on.
>
> **What happened:** what the computer just did, and why.
>
> **If it goes wrong:** the most common problem and its fix.

Words in **bold** the first time you meet them are explained in the [glossary](GLOSSARY.md).

You don't need any operating-system background. You do need:

- basic use of a Linux terminal (`cd`, `ls`, running a command),
- some C (for lesson 3): variables, functions, pointers,
- for lessons 1–2, no assembly knowledge: every line is explained.

---

## Concepts

### Host and guest

You will build operating systems that boot a whole computer. Rebooting your real PC each time would be slow and risky, so we use an **emulator**: a normal program that pretends to be a complete PC.

```mermaid
flowchart LR
    subgraph Host["Your PC (the HOST): Ubuntu"]
        T[Terminal: make] --> Q[QEMU program]
        subgraph Guest["Emulated PC inside QEMU (the GUEST)"]
            C[Virtual CPU] --- R[Virtual RAM]
            C --- D["Virtual disk = our .img / .iso file"]
            C --- S[Virtual serial port COM1]
            C --- V[Virtual VGA screen]
        end
        Q --> Guest
        S -. "text appears in the terminal" .-> T
        V -. "picture appears in a window" .-> Q
    end
```

- The **host** is your real computer. The **guest** is the fake computer inside QEMU.
- The guest's "hard disk" is just a file in our `build/` folder.
- If the guest crashes, you close a window. Your real PC is never touched.

### The serial port: our second screen

Old PCs had a **serial port** (COM1): a cable that sends text one byte at a time. QEMU connects the guest's COM1 to your terminal. Every lesson prints to both the screen *and* COM1, which gives us three useful things:

1. You can see the output in your terminal and copy it.
2. You can run lessons with no window at all (`make lesson2-term`).
3. `make test` can read the output automatically and say PASS or FAIL.

### The tools

| Tool | What it does in this project |
|------|------------------------------|
| `nasm` | **Assembler**: turns our `.asm` text files into raw machine-code bytes |
| `qemu-system-x86_64` | **Emulator**: a whole x86-64 PC (CPU, RAM, disk, screen, serial port) |
| `gcc`, `make` | Compile C programs and the Linux kernel; `make` runs every step for us |
| `bc bison flex libssl-dev libelf-dev dwarves` | Needed by the Linux kernel's own build system |
| `grub-common grub-pc-bin xorriso mtools` | Build a bootable image with the GRUB bootloader |
| `gdb` | Debugger: run a program one instruction at a time |

---

## Steps

### Step 1: Install the tools

**Do:**

```
sudo apt update
```

```
sudo apt install -y build-essential nasm qemu-system-x86 qemu-system-arm grub-common grub-pc-bin xorriso mtools bc bison flex libssl-dev libelf-dev dwarves cpio curl gdb tree python3-pil
```

**You should see:** apt downloading packages, ending without `E:` error lines.

**What happened:** apt installed the programs into `/usr/bin`. `grub-pc-bin` only adds GRUB *files* (we copy them into our images). It does **not** change how your own computer boots.

**If it goes wrong:** `E: Unable to locate package` means the package list is old: run `sudo apt update` again.

### Step 2: Get the project

**Do:**

```
git clone https://github.com/rabbicse/mehmet-linux.git
```

```
cd mehmet-linux/distros/mehmet-linux
```

The repository holds two projects in `distros/`. These lessons use `mehmet-linux`. (The other one, [Tiny Linux](../../tiny-linux/README.md), is a guide where you write every file yourself.)

**You should see:** a new folder `mehmet-linux`. Look inside:

```
tree -L 1
```

**What happened:** git downloaded the source code. The important folders are:

| Folder | Contains |
|--------|----------|
| `bootloader/` | Lessons 1–2: assembly code that runs first |
| `kernel/` | Lesson 3: our list of Linux kernel options |
| `applications/` | Lesson 3: our C programs (`init`, `hello`) |
| `rootfs/` | Files that go into the system (`/etc/os-release`, …) |
| `iso/` | GRUB boot menu and splash screen |
| `scripts/` | Helper scripts that `make` calls |
| `docs/` | These lessons |
| `build/` | Created by `make`: everything generated. Safe to delete |

### Step 3: Ask make what it can do

**Do:**

```
make help
```

**You should see:** a list of commands grouped by lesson.

**What happened:** `make` reads the file `Makefile`. Every lesson step is a short **target** name, for example `make lesson1`, so you never have to type long commands. Open `Makefile` in an editor: each target is a few lines and has a comment.

### Step 4: Run the automatic test

**Do:**

```
make test
```

**You should see:**

```
OK: build/lesson1.img is exactly 512 bytes
OK: build/lesson2.img built
PASS: "Hello from Mehmet Linux!"
PASS: "CPU is now in 64-bit long mode"
SKIP: lesson 3 (run 'make iso' first)
SKIP: lesson 4 install (run 'make iso' first)
```

**What happened:** `make test` built lessons 1 and 2, booted each one in QEMU *without a window*, captured the serial output into `build/test-serial.log` and searched it for the expected text ([`scripts/test-boot.sh`](../scripts/test-boot.sh)). Lessons 3 and 4 are skipped because you haven't built them yet. Each later lesson adds its own `PASS` line.

**If it goes wrong:**
- `nasm: command not found` → step 1 did not finish.
- `FAIL` → paste the output it prints into an issue on GitHub.

---

## Checkpoint

<details><summary>1. Why do we use QEMU instead of booting our code on the real PC?</summary>

It is fast (no reboot), safe (a crash only closes a window, your disks are never touched) and scriptable (`make test` can boot it with no screen and check the output).
</details>

<details><summary>2. Where is the "hard disk" of the guest?</summary>

It is a normal file on the host, for example `build/lesson1.img`. QEMU shows it to the guest as a disk.
</details>

<details><summary>3. Why does every lesson also print to the serial port?</summary>

So the output appears in the terminal (copyable), works without a window, and can be checked automatically by `make test`.
</details>

**Next:** [Lesson 1: the boot sector](01-boot-sector.md)
