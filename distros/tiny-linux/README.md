# Tiny Linux: build your own Linux, step by step

**Goal:** create every file yourself, with vim. At the end you have a 64-bit Linux that boots from an ISO, shows a `mehmet#` prompt, installs itself on a hard disk and keeps your files.

**Time:** about 2 hours, including one kernel build of a few minutes.

## What you will have at the end

<table>
<tr>
<td width="50%" align="center" valign="top"><img src="docs/images/splash-boot.png" alt="Part 11: the start screen"><br><sub>Part 11: the start screen</sub></td>
<td width="50%" align="center" valign="top"><img src="docs/images/splash-off.png" alt="Part 11: switching off"><br><sub>Part 11: switching off</sub></td>
</tr>
<tr>
<td width="50%" align="center" valign="top"><img src="docs/images/install-gpt.png" alt="Part 10: partitions like Ubuntu"><br><sub>Part 10: partitions like Ubuntu</sub></td>
<td width="50%" align="center" valign="top"><img src="docs/images/splash-sizes.png" alt="It fits every screen"><br><sub>It fits every screen</sub></td>
</tr>
</table>

## Architecture

```mermaid
flowchart TB
    subgraph write["You write"]
        A["boot.asm"]
        O["my.config"]
        C["init.c, hello.c, install.c"]
        L["initramfs.list"]
        M["GRUB menus"]
    end
    O --> V["build/vmlinuz"]
    C --> P["static programs"]
    P --> R["initramfs: live system"]
    L --> R
    P --> D["rootfs image: installed system"]
    V --> ISO[("tiny-linux.iso")]
    R --> ISO
    D --> ISO
    M --> ISO
    A --> BS["boot.bin: try it alone"]
    ISO --> Q["QEMU"]
    Q -- "install vda" --> H[("virtual hard disk")]
```

## How the parts are related

```mermaid
flowchart LR
    P1["1<br/>tools"] --> P2["2<br/>boot sector"]
    P1 --> P3["3<br/>kernel"] --> P4["4<br/>first init"] --> P5["5<br/>prompt"] --> P6["6<br/>ISO"] --> P7["7<br/>installer"]
    P7 --> P10["10<br/>partitions"] --> P11["11<br/>splash"]
    P7 -.-> P8["8<br/>make"]
    P7 -.-> P9["9<br/>virt-manager"]
```

An arrow means "do this one first". Dotted arrows are optional parts. Nothing else needs part 2: it shows what happens before Linux starts.

Related pages:

- [mehmet-os](../mehmet-os): a system built with this guide
- [Which lesson explains which part](../../README.md#how-the-folders-are-related)
- [To-do list](../../TODO.md): what is finished and what comes next

## The three rules

**Rule 1: always work in this folder.** Every command in this guide runs in `tiny-linux`. Before you start, and whenever you open a new terminal:

```bash
cd /mnt/7A4CEE3F674E3964/github/mehmet-linux/distros/tiny-linux
```

If a command says `No such file or directory`, you are probably in another folder. `pwd` shows where you are.

**Rule 2: what you write goes in its folder. What is generated goes in `build/`.**

```text
tiny-linux/
├── README.md               this guide
├── bootloader/boot.asm      part 2
├── linux-kernel-src/        part 3
│   ├── linux-7.4/              the kernel source (downloaded)
│   ├── linux -> linux-7.4      a short name for it
│   ├── my.config               your kernel options
│   └── kernel/                 the compiled kernel
├── applications/            parts 4, 5 and 7
│   ├── init/init.c
│   ├── hello/hello.c
│   └── installer/install.c
├── rootfs/initramfs.list    part 4: the files of the live system
├── iso/                     parts 6 and 7: GRUB menus
├── scripts/                 parts 5 and 7
│   ├── build-initramfs.sh      the live system
│   ├── build-rootfs.sh         the installed system
│   ├── build-iso.sh            everything: runs the two above, makes the ISO
│   └── run.sh                  starts Mehmet Linux
├── Makefile                 part 8 (optional)
├── docs/                    parts 10 and 11
├── steps/                   the finished files of parts 10 and 11
└── build/                   everything generated: safe to delete
```

**Rule 3: create files with vim.** A box `vim some/file` is followed by a box with the file's content. Do this:

1. Paste the `vim ...` command and press Enter. Vim opens the file.
2. Press `i`. The bottom line shows `-- INSERT --`.
3. Copy the content box and paste it: **Ctrl+Shift+V**, or right-click and choose **Paste**.
4. Press **Esc**.
5. Type `:wq` and press Enter. (`w` = write the file, `q` = quit.)

Made a mistake? Press **Esc**, type `:q!` and Enter. That quits **without** saving, and you can start again.

To **replace** a file with a new version, delete it first with the `rm` box, then create it again.

### One-time vim setting (optional)

If right-click paste does not work inside vim, vim is using the mouse itself. This turns that off. It changes only vim, in your home folder:

```bash
printf 'source $VIMRUNTIME/defaults.vim\nset mouse=\n' >> ~/.vimrc
```

### Started with the old guide (`FROM-SCRATCH.md`)?

The old guide put every file in one folder. If you used its file list, the tool says `File init could not be opened for reading`. These three commands bring your folder in line with this guide. Then continue at step 4.3.

Copy the kernel to its short name:

```bash
cp linux-kernel-src/kernel/arch/x86/boot/bzImage build/vmlinuz
```

In the file list, your program is `build/init`, not `init`:

```bash
sed -i 's#  init   #  build/init#' rootfs/initramfs.list
```

Check it. The last line must say `build/init`:

```bash
tail -1 rootfs/initramfs.list
```

---

## Part 1: Tools and folders

### Step 1.1: Install the tools

```bash
sudo apt install -y build-essential nasm qemu-system-x86 grub-common grub-pc-bin xorriso mtools bc bison flex libssl-dev libelf-dev cpio curl xxd e2fsprogs vim
```

| Tool | Why |
|---|---|
| `gcc`, `make` (in `build-essential`) | compile C, and run the steps for you |
| `nasm` | turns assembly into machine code |
| `qemu-system-x86` | a fake PC, so your real PC is never touched |
| `grub-*`, `xorriso`, `mtools` | make a bootable ISO |
| `bc bison flex libssl-dev libelf-dev` | needed to build the kernel |
| `e2fsprogs` | `mke2fs`: makes an ext4 filesystem |

### Step 1.2: Make the folders

```bash
mkdir -p bootloader linux-kernel-src applications/init applications/hello applications/installer rootfs iso build
```

---

## Part 2: A program with no operating system

**The idea:** when a PC starts, the **BIOS** reads the first 512 bytes of the disk into memory at `0x7C00`. If they end with `55 AA`, it jumps there. Those 512 bytes are the **boot sector**.

```bash
vim bootloader/boot.asm
```

```asm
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

message: db "Hello, I have no operating system!", 13, 10, 0

times 510-($-$$) db 0       ; fill with zeros up to byte 510
dw 0xAA55                   ; the last two bytes: 55 AA
```

Build it:

```bash
nasm -f bin bootloader/boot.asm -o build/boot.bin
```

Look at the last 16 bytes:

```bash
xxd build/boot.bin | tail -1
```

**You should see** `55aa` at the end:

```text
000001f0: 0000 0000 0000 0000 0000 0000 0000 55aa  ..............U.
```

Run it:

```bash
qemu-system-x86_64 -drive format=raw,file=build/boot.bin
```

**You should see** a window with `Hello, I have no operating system!`. Close it with the mouse.

**What happened:** the fake PC ran your 512 bytes with nothing else. A real bootloader must also switch the CPU to 64-bit mode and load a kernel. GRUB does that for you in part 6. (The full project's [lesson 2](../mehmet-linux/docs/02-bootloader-64bit.md) writes it by hand.)

---

## Part 3: Build the Linux kernel

**The idea:** you start from `tinyconfig`, a kernel with almost everything **off**, and turn on only what you need. It builds in minutes and is less than 2 MB.

### Step 3.1: Download and unpack

```bash
curl -fL -o linux-kernel-src/linux-7.4.tar.xz https://cdn.kernel.org/pub/linux/kernel/v7.x/linux-7.4.tar.xz
```

```bash
tar -xf linux-kernel-src/linux-7.4.tar.xz -C linux-kernel-src
```

Unpacking shows nothing for a few minutes. That is normal. Then give it a short name:

```bash
ln -s linux-7.4 linux-kernel-src/linux
```

Check it:

```bash
head -4 linux-kernel-src/linux/Makefile
```

**You should see** `VERSION = 7` and `PATCHLEVEL = 4`.

### Step 3.2: Choose the kernel options

```bash
vim linux-kernel-src/my.config
```

```text
# ---- basics ----
CONFIG_64BIT=y
CONFIG_LOCALVERSION="-mylinux"
CONFIG_MULTIUSER=y
CONFIG_FUTEX=y
# ---- print messages: screen (tty0, tty1) and serial port (ttyS0) ----
CONFIG_PRINTK=y
CONFIG_TTY=y
CONFIG_VT=y
CONFIG_VT_CONSOLE=y
CONFIG_VGA_CONSOLE=y
CONFIG_SERIAL_8250=y
CONFIG_SERIAL_8250_CONSOLE=y
# ---- run programs, and start from files in RAM ----
CONFIG_BINFMT_ELF=y
CONFIG_BLK_DEV_INITRD=y
CONFIG_RD_GZIP=y
# ---- /dev, /proc and /sys ----
CONFIG_DEVTMPFS=y
CONFIG_DEVTMPFS_MOUNT=y
CONFIG_PROC_FS=y
CONFIG_SYSFS=y
# ---- power off ----
CONFIG_PCI=y
CONFIG_ACPI=y
# ---- disks: virtio (vda), SATA and IDE (sda), CD drive (sr0) ----
CONFIG_BLOCK=y
CONFIG_BLK_DEV=y
CONFIG_VIRTIO_MENU=y
CONFIG_VIRTIO_PCI=y
CONFIG_VIRTIO_BLK=y
CONFIG_SCSI=y
CONFIG_BLK_DEV_SD=y
CONFIG_BLK_DEV_SR=y
CONFIG_ATA=y
CONFIG_SATA_AHCI=y
CONFIG_ATA_PIIX=y
# ---- partitions and filesystems ----
CONFIG_MSDOS_PARTITION=y
CONFIG_EXT4_FS=y
CONFIG_ISO9660_FS=y
```

### Step 3.3: Make the configuration

The almost empty configuration. The kernel is built in `linux-kernel-src/kernel`, so the source stays clean:

```bash
make -C linux-kernel-src/linux O=$PWD/linux-kernel-src/kernel tinyconfig
```

Add your options:

```bash
cat linux-kernel-src/my.config >> linux-kernel-src/kernel/.config
```

Let the kernel check them and add what they depend on:

```bash
make -C linux-kernel-src/kernel olddefconfig
```

Lines like `override: reassigning to symbol` are fine: your line replaced tinyconfig's line. Check three options:

```bash
grep -E '^CONFIG_(64BIT|EXT4_FS|VIRTIO_BLK)=' linux-kernel-src/kernel/.config
```

**You should see:**

```text
CONFIG_64BIT=y
CONFIG_VIRTIO_BLK=y
CONFIG_EXT4_FS=y
```

### Step 3.4: Compile it

```bash
make -C linux-kernel-src/kernel -j$(nproc) bzImage
```

After a few minutes, **you should see:** `Kernel: arch/x86/boot/bzImage is ready`.

### Step 3.5: Copy the kernel to `build/vmlinuz`

The kernel is deep inside `linux-kernel-src/kernel`. Copy it to `build/` under the short name that every later step uses. **Do this again after every kernel build.**

```bash
cp linux-kernel-src/kernel/arch/x86/boot/bzImage build/vmlinuz
```

```bash
ls -lh build/vmlinuz
```

That file, less than 2 MB, is your kernel.

---

## Part 4: The first program Linux runs

**The idea:** when the kernel is ready, it runs exactly **one** program: `/init`, as process number 1 (**PID 1**). It finds `/init` in the **initramfs**: a small archive of files, unpacked into RAM.

### Step 4.1: A very small init

```bash
vim applications/init/init.c
```

```c
#include <stdio.h>
#include <unistd.h>
#include <sys/reboot.h>

int main(void)
{
    printf("\nHello from my own /init! I am process number %d.\n", getpid());
    printf("Power off in 5 seconds.\n");
    sleep(5);
    reboot(RB_POWER_OFF);      /* ask the kernel to switch the PC off */
    return 1;
}
```

```bash
gcc -static -O2 -Wall -o build/init applications/init/init.c
```

**Why `-static`?** A normal program loads the C library from `/lib` when it starts. Your system has no `/lib`, so the library goes inside the program.

### Step 4.2: List the files of your system

The third column is the file on **your** PC. It is a path from the `tiny-linux` folder.

```bash
vim rootfs/initramfs.list
```

```text
# type  name in the new system   file here    mode  user group
dir     /dev                                  0755  0 0
nod     /dev/console                          0600  0 0  c 5 1
dir     /proc                                 0755  0 0
dir     /sys                                  0755  0 0
dir     /bin                                  0755  0 0
file    /init                    build/init   0755  0 0
```

`/dev/console` is a **device file**: the kernel's console. Without it, `printf` has nowhere to go.

### Step 4.3: Pack the files

The kernel source has a small tool for this, in its `scripts` folder. Compile it once:

```bash
gcc -O2 -o build/gen_init_cpio linux-kernel-src/linux/scripts/gen_init_cpio.c
```

Pack:

```bash
build/gen_init_cpio rootfs/initramfs.list | gzip > build/initramfs.gz
```

### Step 4.4: Boot it

```bash
qemu-system-x86_64 -kernel build/vmlinuz -initrd build/initramfs.gz -append quiet
```

**You should see**, in a window:

```text
Hello from my own /init! I am process number 1.
Power off in 5 seconds.
```

Then the fake PC switches off, and the window closes by itself.

| Option | Meaning |
|---|---|
| `-kernel`, `-initrd` | QEMU loads them itself: no bootloader yet |
| `-append` | the **kernel command line**: `quiet` means few messages |

**Try it:** run it again without `-append quiet` to see everything the kernel does first.

---

## Part 5: A prompt with commands

**The idea:** a **shell** is a loop: print a prompt, read a line, run the program with that name. Linux runs a program with two system calls: `fork()` copies the current process, and `execv()` replaces the copy with another program.

### Step 5.1: A second program

```bash
vim applications/hello/hello.c
```

```c
#include <stdio.h>
#include <unistd.h>

int main(void)
{
    printf("Hello World from Mehmet Linux!\n");
    printf("I am process %d, started by process %d.\n", getpid(), getppid());
    return 0;
}
```

```bash
gcc -static -O2 -Wall -o build/hello applications/hello/hello.c
```

### Step 5.2: Replace init with a real one

Delete the small one:

```bash
rm applications/init/init.c
```

Create the new one. Read it from the bottom (`main`) to the top.

```bash
vim applications/init/init.c
```

```c
/* /init: the first program (PID 1). Mounts /dev /proc /sys, then runs
 * one shell on the screen and one on the serial port. */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mount.h>
#include <sys/reboot.h>
#include <sys/sysinfo.h>
#include <sys/utsname.h>
#include <sys/vfs.h>
#include <sys/wait.h>

static void info(void)
{
    struct utsname u;
    struct sysinfo s;
    struct statfs f;

    uname(&u);
    sysinfo(&s);
    statfs("/", &f);
    printf("System : Mehmet Linux (%s)\n", u.machine);
    printf("Kernel : %s %s\n", u.sysname, u.release);
    printf("Memory : %lu MiB\n", s.totalram * s.mem_unit >> 20);
    /* 0xEF53 is the "magic number" of ext4 */
    printf("Root   : %s\n", f.f_type == 0xEF53
           ? "hard disk (ext4), files are kept"
           : "RAM (live system), files are lost at power off");
}

static void ls(const char *path)
{
    struct dirent *e;
    DIR *d = opendir(path);

    if (!d) { printf("ls: %s: %s\n", path, strerror(errno)); return; }
    while ((e = readdir(d)))
        if (e->d_name[0] != '.')
            printf("%s  ", e->d_name);
    printf("\n");
    closedir(d);
}

static void cat(const char *path)
{
    int c;
    FILE *f = fopen(path, "r");

    if (!f) { printf("cat: %s: %s\n", path, strerror(errno)); return; }
    while ((c = fgetc(f)) != EOF)
        putchar(c);
    fclose(f);
}

/* write FILE some words */
static void write_file(char **arg, int n)
{
    FILE *f = fopen(arg[1], "w");

    if (!f) { printf("write: %s: %s\n", arg[1], strerror(errno)); return; }
    for (int i = 2; i < n; i++)
        fprintf(f, "%s%s", arg[i], i < n - 1 ? " " : "\n");
    fclose(f);
    sync();                     /* put it on the disk now, not later */
}

static void power(int how)
{
    sync();                     /* save everything, then lock "/" */
    mount(NULL, "/", NULL, MS_REMOUNT | MS_RDONLY, NULL);
    reboot(how);
}

/* run /bin/NAME as a new process and wait until it ends */
static void run(char **arg)
{
    char path[128];
    pid_t pid;

    snprintf(path, sizeof path, "/bin/%s", arg[0]);
    pid = fork();
    if (pid == 0) {             /* the copy becomes the new program */
        execv(path, arg);
        printf("%s: command not found. Type: help\n", arg[0]);
        fflush(stdout);
        _exit(127);
    }
    waitpid(pid, NULL, 0);
}

static void shell(const char *tty)
{
    char line[256], *arg[32];
    int n, fd;

    setsid();
    fd = open(tty, O_RDWR);
    if (fd < 0)
        _exit(1);
    ioctl(fd, TIOCSCTTY, 0);    /* this terminal belongs to us */
    dup2(fd, 0);                /* 0 = input, 1 = output, 2 = errors */
    dup2(fd, 1);
    dup2(fd, 2);

    printf("\nWelcome to Mehmet Linux! Type: help\n\n");
    info();
    for (;;) {
        printf("\nmehmet# ");
        fflush(stdout);
        if (!fgets(line, sizeof line, stdin))
            _exit(0);

        /* cut the line into words */
        n = 0;
        for (char *w = strtok(line, " \t\r\n"); w && n < 31; w = strtok(NULL, " \t\r\n"))
            arg[n++] = w;
        arg[n] = NULL;
        if (n == 0)
            continue;

        if      (!strcmp(arg[0], "help"))
            printf("info  ls [DIR]  cat FILE  write FILE TEXT  reboot  poweroff\n"
                   "Programs in /bin work too. Look with: ls /bin\n");
        else if (!strcmp(arg[0], "info"))             info();
        else if (!strcmp(arg[0], "ls"))               ls(n > 1 ? arg[1] : "/");
        else if (!strcmp(arg[0], "cat") && n > 1)     cat(arg[1]);
        else if (!strcmp(arg[0], "write") && n > 2)   write_file(arg, n);
        else if (!strcmp(arg[0], "reboot"))           power(RB_AUTOBOOT);
        else if (!strcmp(arg[0], "poweroff"))         power(RB_POWER_OFF);
        else                                          run(arg);
        fflush(stdout);
    }
}

int main(void)
{
    const char *tty[] = { "/dev/tty1", "/dev/ttyS0" };  /* screen, serial */

    mount("dev",  "/dev",  "devtmpfs", 0, NULL);
    mount("proc", "/proc", "proc",     0, NULL);
    mount("sys",  "/sys",  "sysfs",    0, NULL);

    for (int i = 0; i < 2; i++)
        if (fork() == 0)
            shell(tty[i]);

    /* PID 1 must never end. It also cleans up processes that ended. */
    for (;;)
        if (wait(NULL) < 0)
            pause();
}
```

```bash
gcc -static -O2 -Wall -o build/init applications/init/init.c
```

### Step 5.3: Add hello to the file list

Open the list again:

```bash
vim rootfs/initramfs.list
```

Press `G` (capital) to go to the last line, then `o` to start a new line below it. Paste this line, press Esc, then `:wq` and Enter:

```text
file    /bin/hello               build/hello  0755  0 0
```

Pack again:

```bash
build/gen_init_cpio rootfs/initramfs.list | gzip > build/initramfs.gz
```

### Step 5.4: Run it

The same command as in step 4.4:

```bash
qemu-system-x86_64 -kernel build/vmlinuz -initrd build/initramfs.gz -append quiet
```

**You should see**, in the window:

```text
Welcome to Mehmet Linux! Type: help

System : Mehmet Linux (x86_64)
Kernel : Linux 7.4.0-mylinux
Memory : 119 MiB
Root   : RAM (live system), files are lost at power off

mehmet# 
```

**Type in Mehmet Linux**, one at a time (click in the window first):

```text
hello
```

```text
ls /bin
```

```text
write /note.txt my first file
```

```text
cat /note.txt
```

```text
poweroff
```

Start it again and type `cat /note.txt`: you get `No such file or directory`, because the file was only in RAM. Part 7 fixes that. Type `poweroff` to leave.

**Mouse stuck in the window?** Press Ctrl+Alt+G. You can always close the window with the mouse.

**Want to paste commands?** The window cannot paste. This `init` also opens a prompt on the serial port, and `-nographic` connects that to your terminal, where paste works. To leave, type `poweroff`, or hold Ctrl, press A, let go, then press X.

```bash
qemu-system-x86_64 -m 256M -nographic -no-reboot -kernel build/vmlinuz -initrd build/initramfs.gz -append "console=ttyS0 quiet"
```

### Step 5.5: One script for compiling and packing

**The idea:** you typed the same commands again and again. A **shell script** is a text file with commands in it. The terminal runs them for you, from top to bottom.

Scripts get their own folder:

```bash
mkdir -p scripts
```

Create the file, as in rule 3:

```bash
vim scripts/build-initramfs.sh
```

Press `i`, paste this, press Esc, then `:wq` and Enter:

```bash
#!/bin/bash
# Compile init and pack the files of the live system into build/initramfs.gz.
# Run it after you change applications/init/init.c or rootfs/initramfs.list.

set -e              # stop at the first error
set -o pipefail     # also when the first command of a pipe fails
cd "$(dirname "$0")/.."    # go to tiny-linux, the folder above scripts
mkdir -p build

echo "1. Compiling init"
gcc -static -O2 -Wall -o build/init applications/init/init.c

echo "2. Compiling the packing tool"
gcc -O2 -o build/gen_init_cpio linux-kernel-src/linux/scripts/gen_init_cpio.c

echo "3. Packing build/initramfs.gz"
build/gen_init_cpio rootfs/initramfs.list | gzip > build/initramfs.gz

echo "Done!"
```

Allow Ubuntu to run the file as a program (needed only once):

```bash
chmod +x scripts/build-initramfs.sh
```

Run it from the `tiny-linux` folder, like every command in this guide:

```bash
scripts/build-initramfs.sh
```

**You should see:**

```text
1. Compiling init
2. Compiling the packing tool
3. Packing build/initramfs.gz
Done!
```

| Line in the script | Meaning |
|---|---|
| `#!/bin/bash` | always the first line: bash runs this file |
| `# ...` | a comment, for people. Bash skips it |
| `set -e` | stop at the first error, so you never see `Done!` after a mistake |
| `set -o pipefail` | the same for commands joined with a pipe (`\|`) |
| `cd "$(dirname "$0")/.."` | go to `tiny-linux`: the folder where the script is, then one up (`..`) |
| `mkdir -p build` | make the `build` folder if it is not there |
| `echo "..."` | print a message |

The other three lines are the `gcc` and packing commands from steps 4.3 and 5.2. Run the script each time you change `init.c` or `initramfs.list`.

Then start the system:

```bash
qemu-system-x86_64 -kernel build/vmlinuz -initrd build/initramfs.gz -append quiet
```

The script does not compile `hello`. If you change `hello.c`, compile it first with the command from step 5.1.

---

## Part 6: A bootable ISO

**The idea:** until now QEMU loaded your kernel. A real PC needs a **bootloader**. GRUB is the one Ubuntu uses: it shows a menu, then loads the kernel and the initramfs.

### Step 6.1: Write the boot menu

```bash
vim iso/grub.cfg
```

```text
set timeout=3
set default=0

menuentry "Mehmet Linux (live, runs from RAM)" {
    linux  /boot/vmlinuz console=tty0 console=ttyS0 quiet
    initrd /boot/initramfs.gz
}

# Used after part 7, when the ISO is still in the PC.
# hd0 = the disk we booted from (the ISO), hd1 = the next disk
menuentry "Boot the installed system from the hard disk" {
    set root=(hd1,msdos1)
    configfile /boot/grub/grub.cfg
}
```

### Step 6.2: Put the ISO together

`build/iso` is the folder that becomes the ISO:

```bash
mkdir -p build/iso/boot/grub
```

```bash
cp build/vmlinuz build/initramfs.gz build/iso/boot/
```

```bash
cp iso/grub.cfg build/iso/boot/grub/grub.cfg
```

```bash
grub-mkrescue -o build/tiny-linux.iso build/iso
```

### Step 6.3: Boot it

```bash
qemu-system-x86_64 -cdrom build/tiny-linux.iso
```

**You should see**, in a window, the GRUB menu, and after 3 seconds your `mehmet#` prompt.

```text
poweroff
```

**What happened:** the ISO is a **hybrid** image: it works as a CD, a disk or a USB stick. This is a **live** system: nothing is written to any disk.

---

## Part 7: Install it on a hard disk

**The idea:** your installer does what Ubuntu's installer does. It writes three things to an empty disk:

```text
 sector 0      sector 1 ...          sector 2048 (1 MiB) ...
+------------+---------------------+--------------------------------------+
| MBR        | core.img            | partition 1: ext4, label MYLINUX     |
| boot.img + | the rest of GRUB,   | /init /bin /boot/vmlinuz /boot/grub  |
| partitions | can read ext4       |                                      |
+------------+---------------------+--------------------------------------+
```

1. The BIOS loads sector 0, the **MBR**: the start of GRUB plus the **partition table**.
2. That code loads `core.img`, which finds the partition labelled `MYLINUX`.
3. GRUB reads its menu and the kernel from that partition.
4. The kernel uses the same partition as `/`, so your files are on the disk.

The three pieces travel inside the ISO, in a folder `install/`.

**How this part works:** in steps 7.1 to 7.7 you only **create files**. Then two short commands do everything:

```text
bash scripts/build-iso.sh       build everything
bash scripts/run.sh install     start it
```

### Step 7.1: Write the installer

```bash
vim applications/installer/install.c
```

```c
/* /bin/install: copy Mehmet Linux from the ISO to a hard disk.
 * EVERYTHING ON THAT DISK IS ERASED. Usage: install vda */
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <linux/fs.h>

#define START 2048              /* first sector of the partition = 1 MiB */

static void die(const char *what)
{
    printf("install: %s: %s\n", what, strerror(errno));
    exit(1);
}

/* the ISO can be a virtio disk, a SATA/USB disk or a CD drive */
static void mount_iso(void)
{
    const char *name[] = { "vda", "vdb", "sda", "sdb", "sr0", "sr1" };
    char dev[32];

    mkdir("/cdrom", 0755);
    for (int i = 0; i < 6; i++) {
        snprintf(dev, sizeof dev, "/dev/%s", name[i]);
        if (mount(dev, "/cdrom", "iso9660", MS_RDONLY, NULL) < 0)
            continue;
        if (access("/cdrom/install/rootfs.img", R_OK) == 0) {
            printf("1. Found the ISO on %s\n", dev);
            return;
        }
        umount("/cdrom");
    }
    errno = ENOENT;
    die("cannot find the ISO");
}

/* copy a whole file to the disk, starting at byte "to" */
static void copy(const char *file, int disk, off_t to)
{
    static char buf[1 << 20];
    ssize_t n;
    int fd = open(file, O_RDONLY);

    if (fd < 0)
        die(file);
    while ((n = read(fd, buf, sizeof buf)) > 0) {
        if (pwrite(disk, buf, n, to) != n)
            die("writing to the disk");
        to += n;
    }
    if (n < 0)
        die(file);
    close(fd);
}

int main(int argc, char **argv)
{
    unsigned char mbr[512] = { 0 };
    uint32_t start = START, count, disk_id = 0x12345678;
    uint64_t disk_size;
    struct stat st;
    char dev[32];
    int disk, fd;

    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc != 2) {
        printf("Usage: install DISK     example: install vda\n"
               "Everything on that disk is erased!\n");
        return 1;
    }
    mount_iso();

    /* O_EXCL: refuse a disk that is in use, for example the ISO itself */
    snprintf(dev, sizeof dev, "/dev/%s", argv[1]);
    disk = open(dev, O_RDWR | O_EXCL);
    if (disk < 0)
        die(dev);
    if (stat("/cdrom/install/rootfs.img", &st) < 0)
        die("rootfs.img");
    if (ioctl(disk, BLKGETSIZE64, &disk_size) < 0)
        die(dev);
    if (disk_size < START * 512ULL + st.st_size) {
        errno = ENOSPC;
        die(dev);
    }

    printf("2. Copying the system to partition 1\n");
    copy("/cdrom/install/rootfs.img", disk, START * 512LL);

    printf("3. Writing GRUB\n");
    copy("/cdrom/install/core.img", disk, 512);

    printf("4. Writing the MBR and the partition table\n");
    fd = open("/cdrom/install/boot.img", O_RDONLY);
    if (fd < 0 || read(fd, mbr, 440) != 440)    /* only the code part */
        die("boot.img");
    count = st.st_size / 512;
    memcpy(mbr + 440, &disk_id, 4);
    mbr[446] = 0x80;                            /* bootable */
    memset(mbr + 447, 0xFF, 3);                 /* old CHS address: unused */
    mbr[450] = 0x83;                            /* type: Linux */
    memset(mbr + 451, 0xFF, 3);
    memcpy(mbr + 454, &start, 4);               /* first sector */
    memcpy(mbr + 458, &count, 4);               /* number of sectors */
    mbr[510] = 0x55;
    mbr[511] = 0xAA;
    if (pwrite(disk, mbr, 512, 0) != 512 || fsync(disk) < 0)
        die("writing the MBR");

    close(fd);
    umount("/cdrom");
    printf("Done! Mehmet Linux is installed on %s.\n", dev);
    return 0;
}
```

### Step 7.2: Add it to the live system

Open the list, press `G`, then `o`, paste this line, Esc, `:wq`:

```bash
vim rootfs/initramfs.list
```

```text
file    /bin/install             build/install  0755  0 0
```

### Step 7.3: The menu of the installed system

```bash
vim iso/installed.cfg
```

```text
set timeout=3
set default=0

menuentry "Mehmet Linux (installed on the hard disk)" {
    linux /boot/vmlinuz root=PARTUUID=12345678-01 rw rootwait init=/init console=tty0 console=ttyS0 quiet
}
```

There is no `initrd` line: the kernel has its own disk and ext4 drivers, so it uses the partition as `/` directly. `12345678-01` means "partition 1 of the disk with ID 12345678", the ID your installer writes.

### Step 7.4: Script 1, the files of the installed system

The folder `build/rootfs` becomes `/` of the installed system. This script fills it, then turns it into one file, `rootfs.img`.

```bash
mkdir -p scripts
```

```bash
vim scripts/build-rootfs.sh
```

Press `i`, paste this, press Esc, then `:wq` and Enter:

```bash
#!/bin/bash
# Make build/iso/install/rootfs.img: the files of the installed system.
# Run it after you change init, hello, the kernel or iso/installed.cfg.

set -e                     # stop at the first error
cd "$(dirname "$0")/.."    # go to the folder above scripts

echo "1. Making the folders"
mkdir -p build/rootfs/bin build/rootfs/dev build/rootfs/proc build/rootfs/sys build/rootfs/root
mkdir -p build/rootfs/boot/grub/i386-pc
mkdir -p build/iso/install

echo "2. Copying the programs, the kernel and the menu"
cp build/init build/rootfs/init
cp build/hello build/rootfs/bin/hello
cp build/vmlinuz build/rootfs/boot/vmlinuz
cp iso/installed.cfg build/rootfs/boot/grub/grub.cfg

echo "3. Copying GRUB's modules"
cp /usr/lib/grub/i386-pc/*.mod /usr/lib/grub/i386-pc/*.lst build/rootfs/boot/grub/i386-pc/

echo "4. Making build/iso/install/rootfs.img"
rm -f build/iso/install/rootfs.img
mke2fs -q -t ext4 -L MYLINUX -E root_owner=0:0 -d build/rootfs build/iso/install/rootfs.img 64M

echo "Done!"
```

| Part | What it does |
|---|---|
| 1 | makes the folders of the installed system |
| 2 | copies your programs, the kernel and the menu |
| 3 | copies GRUB's modules (its drivers and commands) |
| 4 | `mke2fs` makes a 64 MB ext4 filesystem from the folder, inside one file |

You don't need to run it: script 2 does that.

### Step 7.5: The first GRUB script

A tiny script that goes inside `core.img`. It tells GRUB where the rest is:

```bash
vim iso/early.cfg
```

```text
search --no-floppy --label MYLINUX --set=root
set prefix=($root)/boot/grub
```

### Step 7.6: Script 2, build everything

This script runs all the build commands in the right order. It also runs `build-initramfs.sh` (step 5.5) and `build-rootfs.sh` (step 7.4).

```bash
vim scripts/build-iso.sh
```

Press `i`, paste this, press Esc, then `:wq` and Enter:

```bash
#!/bin/bash
# Build everything and put it in build/tiny-linux.iso.
# Run it after ANY change (only the kernel is not compiled here).

set -e                     # stop at the first error
cd "$(dirname "$0")/.."    # go to the folder above scripts

# Stop with a clear message if a file is missing.
for f in build/vmlinuz iso/grub.cfg iso/installed.cfg iso/early.cfg; do
    if [ ! -f "$f" ]; then
        echo "Missing file: $f"
        exit 1
    fi
done

echo "=== Programs ==="
gcc -static -O2 -Wall -o build/hello applications/hello/hello.c
gcc -static -O2 -Wall -o build/install applications/installer/install.c

echo "=== Live system ==="
bash scripts/build-initramfs.sh
mkdir -p build/iso/boot/grub build/iso/install
cp build/vmlinuz build/initramfs.gz build/iso/boot/
cp iso/grub.cfg build/iso/boot/grub/grub.cfg

echo "=== Installed system ==="
bash scripts/build-rootfs.sh

echo "=== GRUB for the hard disk ==="
grub-mkimage -O i386-pc -o build/iso/install/core.img -c iso/early.cfg -p /boot/grub biosdisk part_msdos ext2 search search_label
cp /usr/lib/grub/i386-pc/boot.img build/iso/install/boot.img

echo "=== ISO ==="
grub-mkrescue -o build/tiny-linux.iso build/iso

echo "All done! The ISO is build/tiny-linux.iso"
```

`grub-mkimage` makes `core.img` with the drivers GRUB needs to read ext4. `boot.img` is the code for the MBR.

### Step 7.7: Script 3, start it

```bash
vim scripts/run.sh
```

Press `i`, paste this, press Esc, then `:wq` and Enter:

```bash
#!/bin/bash
# Start Mehmet Linux in a window.
#   bash scripts/run.sh live       the ISO only
#   bash scripts/run.sh install    the ISO and a hard disk: type "install vda"
#   bash scripts/run.sh disk       the hard disk only

set -e                     # stop at the first error
cd "$(dirname "$0")/.."    # go to the folder above scripts

ISO=build/tiny-linux.iso
DISK=build/disk.img
QEMU="qemu-system-x86_64 -m 256M -no-reboot"

case "$1" in
live)
    $QEMU -cdrom $ISO
    ;;
install)
    # make an empty 512 MB disk, but only if there is none yet
    [ -f $DISK ] || truncate -s 512M $DISK
    $QEMU -drive file=$DISK,format=raw,if=none,id=hdd -device virtio-blk-pci,drive=hdd,bootindex=2 \
          -drive file=$ISO,format=raw,if=none,id=iso,readonly=on -device virtio-blk-pci,drive=iso,bootindex=1
    ;;
disk)
    $QEMU -drive file=$DISK,format=raw,if=virtio
    ;;
*)
    echo "Usage: bash scripts/run.sh live | install | disk"
    exit 1
    ;;
esac
```

`$1` is the word you type after the script's name. `case` chooses what to do with it.

`build/disk.img` is the fake PC's hard disk. It is an ordinary file, so nothing on your real disk can be erased.

### Step 7.8: Build and install

Build everything:

```bash
bash scripts/build-iso.sh
```

**You should see**, at the end, `All done! The ISO is build/tiny-linux.iso`. If you see `Missing file: ...` instead, create that file first.

Start the ISO together with an empty hard disk:

```bash
bash scripts/run.sh install
```

**Type in Mehmet Linux:**

```text
install vda
```

**You should see:**

```text
1. Found the ISO on /dev/vdb
2. Copying the system to partition 1
3. Writing GRUB
4. Writing the MBR and the partition table
Done! Mehmet Linux is installed on /dev/vda.
```

```text
poweroff
```

### Step 7.9: Boot from the hard disk, without the ISO

```bash
bash scripts/run.sh disk
```

**You should see** that the `Root` line changed:

```text
Root   : hard disk (ext4), files are kept
```

```text
write /root/note.txt this file stays
```

```text
poweroff
```

Start it again with the same command, then:

```text
cat /root/note.txt
```

**You should see** `this file stays`. Your operating system installs itself and keeps your files.

```text
poweroff
```

### Part 7 in short

| You want to | Command |
|---|---|
| build everything after a change | `bash scripts/build-iso.sh` |
| start the live system | `bash scripts/run.sh live` |
| install (type `install vda`) | `bash scripts/run.sh install` |
| start the installed system | `bash scripts/run.sh disk` |

---

## Part 8 (optional): The same with make

Your scripts already do everything. This part shows `make`, the tool that most C projects use.

**The idea:** `make` remembers all those commands, and it repeats only the ones whose input files changed.

```bash
vim Makefile
```

```make
# Commands start with ">" here. (make normally wants a Tab, which is
# easily lost with copy and paste.)
.RECIPEPREFIX = >

KSRC   = linux-kernel-src/linux
KOUT   = linux-kernel-src/kernel
GRUB   = /usr/lib/grub/i386-pc
ISO    = build/tiny-linux.iso
QEMU   = qemu-system-x86_64 -m 256M -no-reboot

.PHONY: iso run install-run disk-run clean

# target: the files it is made from
# > how to make it        ($@ = the target, $< = the first file)
iso: $(ISO)

build/boot.bin: bootloader/boot.asm
> nasm -f bin $< -o $@
build/init: applications/init/init.c
> gcc -static -O2 -Wall -o $@ $<
build/hello: applications/hello/hello.c
> gcc -static -O2 -Wall -o $@ $<
build/install: applications/installer/install.c
> gcc -static -O2 -Wall -o $@ $<
build/gen_init_cpio: $(KSRC)/scripts/gen_init_cpio.c
> gcc -O2 -o $@ $<

build/vmlinuz: linux-kernel-src/my.config
> $(MAKE) -C $(KSRC) O=$(CURDIR)/$(KOUT) tinyconfig
> cat linux-kernel-src/my.config >> $(KOUT)/.config
> $(MAKE) -C $(KOUT) olddefconfig
> $(MAKE) -C $(KOUT) -j$(shell nproc) bzImage
> cp $(KOUT)/arch/x86/boot/bzImage $@

build/iso/boot/initramfs.gz: rootfs/initramfs.list build/init build/hello build/install build/gen_init_cpio
> mkdir -p build/iso/boot/grub
> build/gen_init_cpio rootfs/initramfs.list | gzip > $@

build/iso/install/rootfs.img: build/init build/hello build/vmlinuz iso/installed.cfg
> mkdir -p build/rootfs/bin build/rootfs/dev build/rootfs/proc build/rootfs/sys build/rootfs/root build/rootfs/boot/grub/i386-pc build/iso/install
> cp build/init build/rootfs/init
> cp build/hello build/rootfs/bin/hello
> cp build/vmlinuz build/rootfs/boot/vmlinuz
> cp iso/installed.cfg build/rootfs/boot/grub/grub.cfg
> cp $(GRUB)/*.mod $(GRUB)/*.lst build/rootfs/boot/grub/i386-pc/
> rm -f $@
> mke2fs -q -t ext4 -L MYLINUX -E root_owner=0:0 -d build/rootfs $@ 64M

build/iso/install/core.img: iso/early.cfg
> mkdir -p build/iso/install
> grub-mkimage -O i386-pc -o $@ -c $< -p /boot/grub biosdisk part_msdos ext2 search search_label
> cp $(GRUB)/boot.img build/iso/install/boot.img

$(ISO): build/vmlinuz build/iso/boot/initramfs.gz build/iso/install/rootfs.img build/iso/install/core.img iso/grub.cfg
> cp build/vmlinuz build/iso/boot/vmlinuz
> cp iso/grub.cfg build/iso/boot/grub/grub.cfg
> grub-mkrescue -o $@ build/iso

build/disk.img:
> truncate -s 512M $@

# the live system only
run: $(ISO)
> $(QEMU) -drive file=$(ISO),format=raw,if=virtio,readonly=on

# the live system and a hard disk: type "install vda"
install-run: $(ISO) build/disk.img
> $(QEMU) -drive file=build/disk.img,format=raw,if=none,id=hdd -device virtio-blk-pci,drive=hdd,bootindex=2 -drive file=$(ISO),format=raw,if=none,id=iso,readonly=on -device virtio-blk-pci,drive=iso,bootindex=1

# the installed system, without the ISO
disk-run: build/disk.img
> $(QEMU) -drive file=build/disk.img,format=raw,if=virtio

# delete what can be made again, but not the kernel and not your disk
clean:
> rm -rf build/iso build/rootfs build/init build/hello build/install build/gen_init_cpio build/boot.bin build/initramfs.gz $(ISO)
```

Try it: delete the small things, and build them again:

```bash
make clean
```

```bash
make iso
```

It takes seconds: the kernel is newer than `my.config`, so `make` does not build it again.

| Command | What it does |
|---|---|
| `make iso` | builds everything that changed |
| `make run` | starts the live system |
| `make install-run` | live system and a hard disk, to type `install vda` |
| `make disk-run` | starts the installed system |

### Step 8.1: Change something

This is how you work from now on. Open `init.c`:

```bash
vim applications/init/init.c
```

Type `/mehmet#` and Enter: vim jumps to the prompt. Press `i`, change `mehmet#` to `mylinux#`, press Esc, then `:wq`. Then:

```bash
make run
```

**You should see** the `mylinux#` prompt. Only `init` and the images were rebuilt, so it took seconds.

```text
poweroff
```

The installed system on `build/disk.img` still has the old prompt. Run `make install-run` and `install vda` again to update it. That erases the files on the disk.

**Later, in parts 10 and 11:** they bring their own `Makefile`, which knows the new files. The commands stay the same.

---

## Part 9 (optional): virt-manager

Make an empty disk and a virtual machine that boots your ISO first:

```bash
truncate -s 512M build/vm-disk.img
```

```bash
virt-install --connect qemu:///system --name tiny-linux --memory 256 --osinfo generic --import --network none --graphics spice --noautoconsole --disk path=$PWD/build/vm-disk.img,format=raw,bus=virtio,boot.order=2 --disk path=$PWD/build/tiny-linux.iso,format=raw,bus=virtio,readonly=on,boot.order=1
```

Open **virt-manager** and double-click **tiny-linux**. Click in its window and type:

```text
install vda
```

```text
poweroff
```

Take the ISO out, like a USB stick:

```bash
virsh -c qemu:///system detach-disk tiny-linux vdb --config
```

Press ▶ in virt-manager: it starts from its own disk now. To delete the virtual machine:

```bash
virsh -c qemu:///system undefine tiny-linux
```

---

## Parts 10 and 11: more like Ubuntu

Each part has its own page. The finished files are in `steps/`, so you copy them with one command:

- [Part 10: Partitions like Ubuntu](docs/10-disk-like-ubuntu.md): GPT, `/boot`, swap, a `/` that fills the disk, and `/etc/fstab`
- [Part 11: A splash screen](docs/11-splash-screen.md) at boot and at power off, with your own picture

---

## If something goes wrong

| You see | Reason and fix |
|---|---|
| `No such file or directory` on Ubuntu | You are in another folder. Do rule 1 |
| `instruction expected, found 'cat >'` from nasm | A command got into the file. Open it in vim, delete that line (`dd`), `:wq` |
| `sed: preserving permissions ... Operation not permitted` | Harmless on a Windows (NTFS) drive. The change was still made |
| `Kernel panic ... Unable to mount root fs` (live) | No `/init` in the initramfs. Check the `build/init` path in `rootfs/initramfs.list` and pack again |
| The same, on the installed system | Disk or ext4 options missing. Check step 3.3 |
| `Kernel panic ... Attempted to kill init!` | Your `/init` ended. PID 1 must never end |
| `install: /dev/vdb: Device or resource busy` | That disk is the ISO itself. Choose the other one |
| `install: cannot find the ISO` | Started without the ISO. Use `bash scripts/run.sh install` |
| `install: command not found`, and `Root` says `hard disk` | You are in the installed system. Only the live system has the installer |
| `install: command not found`, and `Root` says `RAM` | The ISO has an old `initramfs.gz` without the installer. Check that `rootfs/initramfs.list` has the line of step 7.2, then run `bash scripts/build-iso.sh` |
| `Boot failed: not a bootable disk` | Nothing is installed on `build/disk.img` yet. Do step 7.8 |
| `grub>` instead of a menu, when you start from the ISO | The ISO has no boot menu. Create `iso/grub.cfg` (step 6.1), then run `bash scripts/build-iso.sh` |
| `Failed to get "write" lock` | Another QEMU still uses the disk. Type `poweroff` there first |

## Check yourself

<details><summary>1. Which program does the kernel start first, and what happens if it ends?</summary>

`/init`, as PID 1. If it ends, the kernel stops with a panic: nobody is left to run the system.
</details>

<details><summary>2. Why does the live system need an initramfs, but the installed one does not?</summary>

The live system's files are *in* the initramfs, unpacked into RAM. The installed system's files are in an ext4 partition, which this kernel reads with its built-in drivers.
</details>

<details><summary>3. Why does GRUB need core.img? Why not put everything in the MBR?</summary>

The MBR has only 440 bytes for code. That is too small to understand ext4, so it loads the next, bigger piece.
</details>

## What next?

1. Add a command to `init.c`, for example `mkdir`. The system call is also called `mkdir()`.
2. Write your own program like `hello.c`. Add it to `rootfs/initramfs.list`, `build/rootfs` and the `Makefile`.
3. Give your disk partitions like Ubuntu ([part 10](docs/10-disk-like-ubuntu.md)) and a splash screen ([part 11](docs/11-splash-screen.md)).
4. The full project explains every piece in detail: [lessons](../mehmet-linux/docs/00-setup.md), [glossary](../mehmet-linux/docs/GLOSSARY.md).
