# How I Built Mehmet OS, a Tiny Linux System, from Scratch

### A beginner's guide: from 512 bytes of assembly to a Linux kernel that runs your own program

![Mehmet OS, running from its own hard disk](images/01-cover.png)

You press the power button. A few seconds later, you see a login screen.

What happened in between?

I wanted to know, so I built a very small system by hand and called it **Mehmet OS**. It starts from its own disk, shows its own prompt, and keeps my files. In this article, you will build the core of it too. At the end, a computer will start, load a Linux kernel that **you** compiled, and run a program that **you** wrote as its very first process.

You don't need to know anything about operating systems. You need a little C, a terminal, and about an hour. Part of that hour is waiting for the kernel to compile.

Is it safe? Yes. Everything runs inside QEMU, a program that pretends to be a whole PC. Your real disk and your real system are never touched.

## How a computer starts

Starting a computer is a relay race. Each runner does one small job, then passes the baton to the next one.

1. **The BIOS** is a small program inside the PC. It wakes up first and looks for a disk to start from.
2. **The bootloader** is a small program on that disk. It loads the kernel into memory.
3. **The kernel** is Linux itself. It takes control of the memory, the disks, the keyboard and the screen.
4. **Init** is the first normal program. The kernel starts it, and init starts everything else.

On Ubuntu, the bootloader is called GRUB, and init is called systemd. Today, we write our own init.

One honest note: I did not write the kernel. Mehmet OS uses the real Linux kernel, like Ubuntu and Android do. What I built by hand is what comes around it: the first program, the prompt and the installer. The first program is where we are going today.

## Step 1: Install the tools

I use Ubuntu. (On Windows, Ubuntu inside WSL is an option too. The commands are the same.)

```
sudo apt install -y build-essential nasm qemu-system-x86 bc bison flex libssl-dev libelf-dev cpio curl xxd
```

Make a folder for the project. Run every command in this article from inside it.

```
mkdir -p ~/my-linux
cd ~/my-linux
```

## Step 2: Run a program with no operating system

Before Linux, let's meet the first runner in the race.

When a PC starts from a disk in the classic way, the BIOS reads the first 512 bytes of that disk into memory. If the last two bytes are `55 AA`, it says "this can start a computer" and runs them. These 512 bytes are called the **boot sector**.

So, let's write one. Save this as `boot.asm`:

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

message: db "Hello from Mehmet OS!", 13, 10, 0

times 510-($-$$) db 0       ; fill with zeros up to byte 510
dw 0xAA55                   ; the last two bytes: 55 AA
```

Don't worry if assembly is new to you. The program does one thing: it takes the letters of a message, one by one, and asks the BIOS to print each of them.

Turn it into machine code and start a PC with it:

```
nasm -f bin boot.asm -o boot.bin
qemu-system-x86_64 -drive format=raw,file=boot.bin
```

![A PC running 512 bytes of my own code, and nothing else](images/02-boot-sector.png)

There is no Linux here, no Windows, no files. Only a CPU and your 512 bytes. Close the window when you have enjoyed it long enough.

A real bootloader continues from here and loads a kernel. That is a big topic of its own, so for now QEMU will do that job for us.

## Step 3: Build a very small Linux kernel

The kernel of Ubuntu supports thousands of devices. Ours needs almost none of them, so we start with nearly everything switched **off** and add only what we need. That keeps the kernel small and the build short.

Download the source code (about 165 MB) and unpack it. Unpacking prints nothing for a while. That is normal.

```
curl -fLO https://cdn.kernel.org/pub/linux/kernel/v7.x/linux-7.4.tar.xz
tar -xf linux-7.4.tar.xz
```

Now save our shopping list as `my.config`:

```
# a 64-bit kernel with our own name in the version
CONFIG_64BIT=y
CONFIG_LOCALVERSION="-mehmet-os"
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

Three commands turn this list into a complete configuration:

```
make -C linux-7.4 O=$PWD/kernel tinyconfig
cat my.config >> kernel/.config
make -C kernel olddefconfig
```

The first one creates `tinyconfig`, the smallest configuration there is. The second one adds our list to it. The third one lets the kernel fill in everything our options depend on. You will see a few lines with `override: reassigning to symbol`. They are fine: our choice replaced the old one.

Now compile it. This takes a few minutes, depending on your PC:

```
make -C kernel -j$(nproc) bzImage
```

When you see `Kernel: arch/x86/boot/bzImage is ready`, copy the result to a simple name and look at its size:

```
cp kernel/arch/x86/boot/bzImage vmlinuz
ls -lh vmlinuz
```

Mine is 1.3 MB. That is a complete Linux kernel, smaller than one photo from a phone.

## Step 4: Write the first program Linux runs

When the kernel is ready, it starts exactly one program: `/init`. It gets process number 1, so people call it **PID 1**. Every other program on a Linux system is a child, grandchild or great-grandchild of PID 1.

Ours says hello and then switches the computer off. Save it as `init.c`:

```
#include <stdio.h>
#include <unistd.h>
#include <sys/reboot.h>

int main(void)
{
    printf("\nHello from Mehmet OS! I am process number %d.\n", getpid());
    printf("Power off in 5 seconds.\n");
    sleep(5);
    reboot(RB_POWER_OFF);      /* ask the kernel to switch the PC off */
    return 1;
}
```

Compile it:

```
gcc -static -O2 -Wall -o init init.c
```

The word `-static` matters. A normal program borrows its C library from the folder `/lib` when it starts. Our system has no `/lib`. It has almost nothing! So we pack the library inside the program itself.

## Step 5: Give the kernel its files

Where does the kernel find `/init`? We have no disk yet. The answer is the **initramfs**: a small archive, a bit like a zip file, that the kernel unpacks into memory when it starts.

We describe what goes in it. Save this as `files.list`:

```
dir   /dev                   0755 0 0
nod   /dev/console           0600 0 0 c 5 1
file  /init           init   0755 0 0
```

That is our whole Linux system: one folder, one device and one program. `/dev/console` is the screen. Without it, `printf` would have nowhere to print.

The kernel source includes a small tool that packs this list. Compile the tool, then use it:

```
gcc -O2 -o gen_init_cpio linux-7.4/scripts/gen_init_cpio.c
./gen_init_cpio files.list | gzip > initramfs.gz
```

## Step 6: Start your system

This is the moment:

```
qemu-system-x86_64 -kernel vmlinuz -initrd initramfs.gz -append quiet
```

![My own program, running as process number 1](images/03-first-init.png)

**Process number 1.** On your Ubuntu, that place belongs to systemd. Here, it belongs to about ten lines of C that you typed.

After five seconds, the virtual PC switches itself off and the window closes.

Want to see how much the kernel does before your program starts? Run it again without `-append quiet`.

## Step 7: Now break it

Breaking things on purpose is the best way to learn. Delete the line with `reboot(...)` from `init.c`, then build and start it again:

```
gcc -static -O2 -Wall -o init init.c
./gen_init_cpio files.list | gzip > initramfs.gz
qemu-system-x86_64 -kernel vmlinuz -initrd initramfs.gz -append quiet
```

After five seconds, you get this:

![Kernel panic: PID 1 ended](images/04-kernel-panic.png)

A **kernel panic**! Our program ended, and PID 1 must never end. Without it, nobody is left to run the system, so the kernel stops everything.

If you ever see `Attempted to kill init!` on a real machine, you now know what it means. Close the window, and put the line back.

## If something goes wrong

- **`No such file or directory`:** you are probably in another folder. Run `cd ~/my-linux` and try again.
- **`No working init found`:** the kernel started, but could not run your program. Check the `/init` line in `files.list`, and check that you compiled with `-static`. Then pack the files again.
- **The mouse is stuck in the QEMU window:** press Ctrl+Alt+G.

## From here to Mehmet OS

You now have the heart of Mehmet OS: a kernel and a first program. Three more steps turn it into a system you can use.

**1. A prompt.** A shell sounds difficult, but it is a loop: print a prompt, read a line, run the program with that name. In Mehmet OS, `/init` does this itself. Its prompt is `mehmet#`, and it knows commands like `ls`, `cat`, `write` and `poweroff`.

**2. A bootable ISO.** Until now, QEMU loaded our kernel. A real PC needs a bootloader, so Mehmet OS uses GRUB, the same one as Ubuntu. One command puts GRUB, the kernel and the files into a single ISO file.

**3. An installer.** The ISO runs from memory, so your files are gone when you switch off. That is why Mehmet OS has a small installer. You type `install vda`, and it copies the system to an empty (virtual) hard disk:

![Mehmet OS installs itself on a virtual hard disk](images/05-installer.png)

After that, the system starts from its own disk, without the ISO. Write a file, switch off, start again, and the file is still there.

All the code is free on GitHub:

https://github.com/rabbicse/mehmet-linux

- `distros/mehmet-os` is the system from this article.
- `distros/tiny-linux` is the step-by-step guide I followed. You type every file yourself, and each step shows what you should see on the screen.

All of it is written in C, but the kernel does not care about the language. It runs any program that brings everything with it. A small **Rust** program works on Mehmet OS without any change. **Go** needs two more kernel options.

My next plans are a modern partition table, swap, and a splash screen, like Ubuntu has.

## What to remember

- The BIOS starts the bootloader, the bootloader starts the kernel, and the kernel starts init.
- A boot sector is only 512 bytes, and it ends with `55 AA`.
- The first program is PID 1, and it must never end.
- An operating system is not magic. It is a chain of small programs, and you can write some of them yourself.

Did it work on your PC? Did you get stuck somewhere? Tell me in the comments, and I will try to help.
