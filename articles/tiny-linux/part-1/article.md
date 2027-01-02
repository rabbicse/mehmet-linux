# Linux by Hand, Part 1: Become Process Number 1

### 512 bytes of assembly, a 1.3 MB kernel, and about ten lines of C that become process number 1. No operating system knowledge needed.

![Where this series is going: your own Linux, waiting for your command](images/01-cover.png)

*Where this series is going: your own Linux, waiting for your command*

You press the power button. A few seconds later, you see a login screen.

**What happened in between?**

I wanted to know, so I built a very small Linux distro by hand, made for learning. I call it **Linux by Hand**. It is not a system for daily work. It is small enough to understand every step.

This is **Part 1** of a series in which you build it too, one piece at a time. By the end of this part, you will have:

- run your own code on a PC with **no operating system at all**
- compiled a Linux kernel that is smaller than one photo from a phone
- written the **first program** that Linux starts
- crashed the kernel on purpose, and understood why

Here is a preview of the result. A PC starts, and the first thing Linux runs is your program:

![Preview: the PC starts, and your own program speaks first](images/01b-preview.gif)

*Preview: the PC starts, and your own program speaks first*

You need a little C, a terminal, and about an hour. Part of that hour is waiting for the kernel to compile.

**Is it safe?** Yes. Everything runs inside QEMU, a program that pretends to be a whole PC. Your real disk and your real system are never touched.

## What happens after you press the power button

Starting a computer is a relay race. Each runner does one small job, then passes the baton to the next one.

![Four runners start a computer. Today, you build the last two](images/02-boot-chain.png)

*Four runners start a computer. Today, you build the last two*

1. **The BIOS** is a small program inside the PC. It wakes up first and looks for a disk to start from.
2. **The bootloader** is a small program on that disk. It loads the kernel into memory.
3. **The kernel** is Linux itself. It takes control of the memory, the disks, the keyboard and the screen.
4. **Init** is the first normal program. The kernel starts it, and init starts everything else.

On Ubuntu, the bootloader is called GRUB, and init is called systemd. Today, you compile your own kernel and write your own init.

**One honest note:** I did not write the kernel. Linux by Hand uses the real Linux kernel, like Ubuntu and Android do. What I built by hand is what comes around it: the first program, the prompt and the installer. The first program is where we are going today.

## Step 1: Install the tools

I use Ubuntu. (On Windows, Ubuntu inside WSL is an option too. The commands are the same.) Open a terminal and install the tools.

**▶️ Run in the terminal:**

```
sudo apt install -y build-essential nasm qemu-system-x86 bc bison flex libssl-dev libelf-dev cpio curl xxd
```

Now make a folder for the project, and go into it.

**▶️ Run in the terminal:**

```
mkdir -p ~/my-linux
cd ~/my-linux
```

**Stay in this folder for the whole article.** Every file goes into it, and every command runs from it. If you close the terminal and come back later, type `cd ~/my-linux` first.

At the end of this part, it will look like this:

```
my-linux/
├── boot.asm             you type this   (Step 2)
├── boot.bin             the boot sector
├── linux-7.4.tar.xz     the download    (Step 3)
├── linux-7.4/           the kernel's source code
├── my.config            you type this
├── kernel/              where the kernel is built
├── vmlinuz              the finished kernel
├── init.c               you type this   (Step 4)
├── init                 your program, compiled
├── files.list           you type this   (Step 5)
├── gen_init_cpio        the packing tool
└── initramfs.gz         your packed system
```

**You type only four files.** The commands create all the others. And only two of them start your Linux: `vmlinuz` and `initramfs.gz`.

### How to follow the steps

There are two kinds of boxes in this article, and the line above each box tells you which one it is:

- **📄 New file** means: create a file with this name, and put the text of the box **into the file**.
- **▶️ Run in the terminal** means: type the text of the box **into the terminal**, and press Enter after each line.

To create a file, use any text editor. The simplest one is already in your terminal, and it is called `nano`. For the first file, `boot.asm`, it works like this:

1. Type `nano boot.asm` and press Enter. An empty editor opens.
2. Type the text of the box, or paste it with Ctrl+Shift+V.
3. Press Ctrl+O and then Enter to save.
4. Press Ctrl+X to close the editor. You are back in the terminal.

Do you prefer VS Code? Open the folder `my-linux` in it, and create the files there. Only the name and the folder must be right.

## Step 2: Run 512 bytes with no operating system

Before Linux, let's meet the first runner in the race.

When a PC starts from a disk in the classic way, the BIOS reads the first 512 bytes of that disk into memory. If the last two bytes are `55 AA`, it says "this can start a computer" and runs them. These 512 bytes are called the **boot sector**.

So, let's write one.

**📄 New file: `~/my-linux/boot.asm`**

```
BITS 16                     ; the CPU starts in old 16-bit mode
ORG 0x7C00                  ; the BIOS loads us at this address

start:
    xor ax, ax
    mov ds, ax              ; data segment = 0
    mov ss, ax
    mov sp, 0x7C00          ; the stack grows down, below our code
    cld
    mov si, message         ; SI points to the text

print:
    lodsb                   ; AL = next letter, SI moves forward
    test al, al
    jz done                 ; a 0 byte ends the text
    mov ah, 0x0E            ; BIOS function: print one letter
    mov bx, 7
    int 0x10                ; call the BIOS
    jmp print

done:
    hlt                     ; sleep
    jmp done                ; if something wakes us, sleep again

message: db "Hello from Linux by Hand!", 13, 10, 0

times 510-($-$$) db 0       ; fill with zeros up to byte 510
dw 0xAA55                   ; the last two bytes: 55 AA
```

Don't worry if assembly is new to you. The program does one thing: it takes the letters of a message, one by one, and asks the BIOS to print each of them. These are the lines that matter:

- **`ORG 0x7C00`** is the place in memory where every classic BIOS puts the boot sector. Our code must know its own address to find the message.
- **`int 0x10`** is a call for help. There is no `printf` here, because there is no system. But the BIOS can print a letter, so we ask it.
- **`hlt`** puts the CPU to sleep. A program normally ends and returns to the system. We have no system to return to.
- **`times 510`** fills the rest with zeros. Our code and message need only 58 bytes.
- **`dw 0xAA55`** writes the two magic bytes. The CPU stores the small byte first, so on the disk they are `55 AA`.

Now turn the file into machine code, and start a PC with it. The first command creates `boot.bin`. The second one opens a new window, which is your virtual PC.

**▶️ Run in the terminal:**

```
nasm -f bin boot.asm -o boot.bin
qemu-system-x86_64 -drive format=raw,file=boot.bin
```

![A PC running 512 bytes of my own code, and nothing else](images/03-boot-sector.png)

*A PC running 512 bytes of my own code, and nothing else*

**There is no Linux here, no Windows, no files. Only a CPU and your 512 bytes.** Close the window when you have enjoyed it long enough. The terminal waits until you do.

Do you want to see the magic bytes? Look at the end of the file. The last four characters of the numbers are `55aa`.

**▶️ Run in the terminal:**

```
xxd boot.bin | tail -n 1
```

**✅ New in your folder:** `boot.asm` and `boot.bin`.

## What a real bootloader does

Our 512 bytes print a message and stop. A bootloader starts in the same place, but it has a bigger job: find the Linux kernel on the disk, put it in memory, and start it.

There is a problem. Our kernel will be about 2,500 times bigger than a boot sector. And 512 bytes are not even enough for a program that can read files.

GRUB, the bootloader of Ubuntu, solves this with a trick: **it starts itself in two stages.**

![How GRUB starts Linux from a disk, in the classic BIOS way](images/04-grub.png)

*How GRUB starts Linux from a disk, in the classic BIOS way*

- **Stage 1** is a boot sector, like yours. It is exactly 512 bytes and ends with `55 AA`. It only knows where on the disk the rest of GRUB is, loads it, and jumps to it.
- **Stage 2** has more space, so it can do more. It understands file systems, so it can open files by name. It shows the menu that you may know from Ubuntu.

The menu is a text file. One entry looks like this. **Only read this one. You don't need to type it:**

```
menuentry "Linux by Hand" {
    linux  /boot/vmlinuz
    initrd /boot/initramfs.gz
}
```

The line `linux` names the kernel. The line `initrd` names the first files for it. GRUB copies both into memory and jumps to the kernel. From that moment, GRUB is finished, and Linux is in control.

Newer PCs use **UEFI** in place of the BIOS. UEFI can read files itself, so it opens the bootloader as a normal file and does not need the 512-byte trick. The idea is the same: something small loads something bigger.

In this part, **QEMU does the bootloader's job**: we give it the same two files, and it puts them in memory. In Part 4, you will use GRUB itself.

## Step 3: Compile a kernel smaller than a photo

The kernel of Ubuntu supports thousands of devices. Ours needs almost none of them, so we start with nearly everything switched **off** and add only what we need. That keeps the kernel small and the build short.

Download the source code (about 165 MB) and unpack it. Unpacking prints nothing for a while. That is normal.

**▶️ Run in the terminal:**

```
curl -fLO https://cdn.kernel.org/pub/linux/kernel/v7.x/linux-7.4.tar.xz
tar -xf linux-7.4.tar.xz
```

You now have a new folder, `linux-7.4`. You don't need to change anything in it. Our shopping list goes **next to** that folder, not inside it.

**📄 New file: `~/my-linux/my.config`**

```
# a 64-bit kernel with our own name in the version
CONFIG_64BIT=y
CONFIG_LOCALVERSION="-linux-by-hand"
# print messages on the screen
CONFIG_PRINTK=y
CONFIG_TTY=y
CONFIG_VT=y
CONFIG_VT_CONSOLE=y
CONFIG_VGA_CONSOLE=y
# run programs, and start from files in memory
CONFIG_BINFMT_ELF=y
CONFIG_BLK_DEV_INITRD=y
CONFIG_RD_GZIP=y
# switch the power off
CONFIG_PCI=y
CONFIG_ACPI=y
```

Three commands turn this list into a complete configuration. They put it in a new folder, `kernel`.

**▶️ Run in the terminal:**

```
make -C linux-7.4 O=$PWD/kernel tinyconfig
cat my.config >> kernel/.config
make -C kernel olddefconfig
```

The first one creates `tinyconfig`, the smallest configuration there is. The second one adds our list to it. The third one lets the kernel fill in everything our options depend on. You will see a few lines with `override: reassigning to symbol`. They are fine: our choice replaced the old one.

Now compile it. This takes a few minutes, depending on your PC.

**▶️ Run in the terminal:**

```
make -C kernel -j$(nproc) bzImage
```

When you see `Kernel: arch/x86/boot/bzImage is ready`, copy the result into your project folder with a simple name, and look at its size.

**▶️ Run in the terminal:**

```
cp kernel/arch/x86/boot/bzImage vmlinuz
ls -lh vmlinuz
```

**Mine is 1.3 MB.** That is a complete Linux kernel.

**✅ New in your folder:** `linux-7.4.tar.xz`, `linux-7.4`, `my.config`, `kernel` and `vmlinuz`.

## Step 4: Write process number 1

When the kernel is ready, it starts exactly one program: `/init`. It gets process number 1, so people call it **PID 1**. Every other program on a Linux system is a child, grandchild or great-grandchild of PID 1.

Ours says hello and then switches the computer off.

**📄 New file: `~/my-linux/init.c`**

```
#include <stdio.h>
#include <unistd.h>
#include <sys/reboot.h>

int main(void)
{
    printf("\nHello from Linux by Hand! I am process number %d.\n", getpid());
    printf("Power off in 5 seconds.\n");
    sleep(5);
    reboot(RB_POWER_OFF);      /* ask the kernel to switch the PC off */
    return 1;
}
```

Compile it. This creates the program `init`.

**▶️ Run in the terminal:**

```
gcc -static -O2 -Wall -o init init.c
```

The word `-static` matters. A normal program borrows its C library from the folder `/lib` when it starts. Our system has no `/lib`. It has almost nothing! So we pack the library inside the program itself.

**✅ New in your folder:** `init.c` and `init`.

## Step 5: Pack a whole Linux system in three lines

Where does the kernel find `/init`? We have no disk yet. The answer is the **initramfs**: a small archive, a bit like a zip file, that the kernel unpacks into memory when it starts.

We describe what goes in it.

**📄 New file: `~/my-linux/files.list`**

```
dir   /dev                   0755 0 0
nod   /dev/console           0600 0 0 c 5 1
file  /init           init   0755 0 0
```

The last line says: take the file `init` from my project folder, and put it into the new system as `/init`.

Do not mix up these two places. `my-linux` is your workshop on Ubuntu. The list describes the folders **inside** the new system. This box is only a picture of it, so there is nothing to type:

```
/
├── dev/
│   └── console          the screen
└── init                 your program
```

**That is our whole Linux system:** one folder, one device and one program. `/dev/console` is the screen. Without it, `printf` would have nowhere to print.

The kernel source includes a small tool that packs this list. Compile the tool, then use it.

**▶️ Run in the terminal:**

```
gcc -O2 -o gen_init_cpio linux-7.4/scripts/gen_init_cpio.c
./gen_init_cpio files.list | gzip > initramfs.gz
```

**✅ New in your folder:** `files.list`, `gen_init_cpio` and `initramfs.gz`. Now it looks like the map in Step 1.

## Step 6: Press the power button

This is the moment. You are still in `~/my-linux`.

**▶️ Run in the terminal:**

```
qemu-system-x86_64 -kernel vmlinuz -initrd initramfs.gz -append quiet
```

![My own program, running as process number 1](images/05-first-init.png)

*My own program, running as process number 1*

**You are process number 1.** On your Ubuntu, that place belongs to systemd. Here, it belongs to about ten lines of C that you typed.

Do you see the line `Booting from ROM...`? That is QEMU playing the bootloader. In Step 2, the same line said `Booting from Hard Disk...`, because the BIOS was starting your own boot sector.

After five seconds, the virtual PC switches itself off and the window closes.

Want to see how much the kernel does before your program starts? Run it again without `-append quiet`.

## Step 7: Crash it on purpose

Breaking things on purpose is the best way to learn. Open `init.c` again with `nano init.c`, delete the line with `reboot(...)`, and save the file. Then compile it, pack it and start it again.

**▶️ Run in the terminal:**

```
gcc -static -O2 -Wall -o init init.c
./gen_init_cpio files.list | gzip > initramfs.gz
qemu-system-x86_64 -kernel vmlinuz -initrd initramfs.gz -append quiet
```

After five seconds, you get this:

![Kernel panic: PID 1 ended](images/06-kernel-panic.png)

*Kernel panic: PID 1 ended*

**A kernel panic!** Our program ended, and PID 1 must never end. Without it, nobody is left to run the system, so the kernel stops everything.

If you ever see `Attempted to kill init!` on a real machine, you now know what it means. Close the window, put the line back in `init.c`, and run the three commands again. Now your system is healthy for Part 2.

## If something goes wrong

- **`No such file or directory`:** you are probably in another folder. Run `cd ~/my-linux` and try again. If it still happens, type `ls` and compare the names with the map in Step 1.
- **`No working init found`:** the kernel started, but could not run your program. Check the `/init` line in `files.list`, and check that you compiled with `-static`. Then pack the files again.
- **The mouse is stuck in the QEMU window:** press Ctrl+Alt+G.

## What comes next in this series

You now have the heart of Linux by Hand: a kernel and a first program. **Keep your `~/my-linux` folder.** Five more parts turn it into a system that you can carry in your pocket.

**Part 2: A prompt that listens.**

- **Your own shell.** It sounds difficult, but it is a loop: print a prompt, read a line, run the program with that name.
- **Your own commands,** like `ls`, `cat` and `poweroff`.

**Part 3: Apps in Go, Rust and Python, not only C.**

- **Go and Rust.** Each app becomes one single file, like your C program. You copy it into the system, and it runs.
- **Python.** It is not one file. It brings an interpreter and a library with it, and you will see how to pack them.
- **Which one is the smallest?** You will compare the size of the same app in all four languages.

**Part 4: Boot it from a USB stick.**

- **A real bootloader.** Until now, QEMU loaded our kernel. A real PC needs a bootloader. You will use GRUB, the same one as Ubuntu.
- **One ISO file** with everything inside: GRUB, the kernel and your programs.
- **A live USB stick.** You will copy the ISO to a USB stick and start your Linux from it.

**Part 5: Install it on a disk.**

- **Your own installer.** A live system runs from memory, so your files are gone when you switch off. You will write a small program that copies the system to an empty (virtual) hard disk.
- **A modern partition table, like on Ubuntu,** with separate places for GRUB, `/boot`, swap and your files.
- **Swap,** space on the disk that helps when the memory is full.

**Part 6: Add a splash screen.**

- **Your own start screen, like Ubuntu.** A ring turns, a bar shows the progress, and a message says what the system is doing.
- **You draw it yourself,** pixel by pixel, with a small C program. You see it again when you switch off.

This is where we are going. In Part 5, you type `install vda`, and Linux by Hand installs itself:

![Linux by Hand installs itself on a virtual hard disk](images/07-installer.png)

*Linux by Hand installs itself on a virtual hard disk*

After that, it starts from its own disk, without the ISO. Write a file, switch off, start again, and the file is still there:

![Started from its own disk, and the file is still there](images/08-own-disk.png)

*Started from its own disk, and the file is still there*

On these two screens, the system calls itself "Mehmet Linux". That is the name of my whole project on GitHub. In your own copy, you can write any name you like.

## Cannot wait for Part 2?

The complete guide and all the code are free on GitHub:

https://github.com/rabbicse/mehmet-linux

- `distros/tiny-linux` is the complete step-by-step guide. In the repository, it is called Tiny Linux. You type every file yourself, and each step shows what you should see on the screen.
- `distros/mehmet-linux` is the bigger project, for when you want more detail. It has finished code, lessons and automatic tests.

**Do you prefer Go, Rust or Python?** The kernel does not care about the language. It runs any program that finds everything it needs. That is Part 3.

## Four things to remember

- The BIOS starts the bootloader, the bootloader starts the kernel, and the kernel starts init.
- A boot sector is only 512 bytes, and it ends with `55 AA`. That is why GRUB starts in two stages.
- The first program is PID 1, and it must never end.
- **An operating system is not magic.** It is a chain of small programs, and you can write some of them yourself.

## Your turn: what does your process number 1 say?

Change the text in `printf`, build it again, and start it. Then **write your line in the comments**. I would like to see what the first program on your Linux says.

Stuck somewhere? Tell me the step and the message on your screen, and I will try to help.

## 📚 The whole series

- Part 1: Become Process Number 1 (you are here)
- [Part 2: A Prompt That Listens](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-2-a-prompt-that-listens-4c376f844b3a)
- [Part 3: Apps in Go, Rust and Python](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-3-apps-in-go-rust-and-python-027ca1cf3e35)
- [Part 4: Boot It from a USB Stick](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-4-boot-it-from-a-usb-stick-9ee5c93b2719)
- [Part 5: Install It on a Disk](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-5-install-it-on-a-disk-3f287aa491bd)
- [Part 6: Add a Splash Screen](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-6-add-a-splash-screen-dfe1b6f77200)

## 🙌 Thanks for Reading!

This article is part of the **"Linux by Hand"** series, where we build a small, complete Linux system from scratch: from the first 512 bytes to a system that installs itself on a disk.

If you enjoyed this article, **follow me** to get Part 2, and for more content on software architecture, AI, Machine Learning, Python, Java, .NET, Golang, DevOps and CI/CD, Linux, cloud-native development and event-driven systems.

Your 👏 claps, comments, and shares help keep this knowledge flowing to the community!

## 📌 Let's Connect

💼 [LinkedIn](https://www.linkedin.com/in/mehedicse/)

💻 [GitHub](https://github.com/rabbicse)

📰 Newsletter — Stay updated with fresh content & insights

🎥 [YouTube](https://www.youtube.com/@TechWithMehediHasan) — Tutorials & architecture deep dives

💬 **Have feedback, questions, or topic suggestions?** Drop a comment — I'd love to hear from you.

🚀 **Let's keep building, one small program at a time!**
