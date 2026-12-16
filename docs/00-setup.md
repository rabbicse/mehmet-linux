# Lesson 0: Setup

**Goal:** install the tools and understand what each one does.

## The tools

| Tool | Role in this project |
|------|----------------------|
| `nasm` | Assembler: turns our `.asm` text into raw machine code bytes |
| `qemu-system-x86_64` | Emulates a whole PC (CPU, RAM, disk, screen, serial port) |
| `gcc`, `make` | Compile C code and the Linux kernel |
| `bc bison flex libssl-dev libelf-dev` | Needed by the Linux kernel's build system |
| `grub-mkrescue`, `xorriso`, `mtools`, `grub-pc-bin` | Build a bootable CD image with GRUB |
| `gdb` | Debugger: step through the CPU one instruction at a time |

## Step 1: install

```
sudo apt update
```

```
sudo apt install -y build-essential nasm qemu-system-x86 qemu-system-arm grub-common grub-pc-bin xorriso mtools bc bison flex libssl-dev libelf-dev dwarves cpio curl gdb tree
```

> Installing `grub-pc-bin` only adds files. It does **not** change how your own computer boots.

## Step 2: get the project

```
git clone https://github.com/rabbicse/mehmet-linux.git
```

```
cd mehmet-linux
```

## Step 3: verify

```
make help
```

```
make test
```

You should see two `PASS` lines. If so, you are ready for [Lesson 1](01-boot-sector.md).

## Host vs. guest

```mermaid
flowchart LR
    subgraph Host["Your PC: Ubuntu 26.04"]
        T[Terminal: make] --> Q[QEMU process]
        subgraph Guest["Emulated PC inside QEMU"]
            C[Virtual CPU] --- R[Virtual RAM]
            C --- D["Virtual disk = our .img / .iso"]
            C --- S[Virtual COM1] 
            C --- V[Virtual VGA]
        end
        Q --> Guest
        S -. "-serial stdio" .-> T
    end
```

The guest's serial port is wired to your terminal, which is why boot messages show up in both the QEMU window and the terminal.
