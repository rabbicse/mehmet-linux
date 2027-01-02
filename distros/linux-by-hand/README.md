# Linux by Hand

This is the finished system of the six articles "Linux by Hand". The articles are in [articles/tiny-linux](../../articles/tiny-linux). The files here are the files you have after Part 6.

## 1. Install the tools (Ubuntu)

```
sudo apt install -y build-essential nasm qemu-system-x86 bc bison flex libssl-dev libelf-dev cpio curl xxd golang-go rustc python3 grub-pc-bin grub-common xorriso mtools
```

## 2. Build everything

Open a terminal in this folder. The first time takes a while: the kernel is downloaded and compiled.

```
bash setup.sh
```

You should see `The ISO is ready: linux-by-hand.iso`.

After you change a program, this is enough:

```
bash build.sh
```

After you change `my.config`, run `bash build-kernel.sh` first.

## 3. Start it

Install it on the virtual disk. At the prompt, type `install vda`, then `yes`, then `poweroff`. This erases `disk.img`.

```
bash run.sh install
```

Start the installed system. You should see the splash screen and then the `#` prompt.

```
bash run.sh disk
```

Other ways to start it:

| Command | What starts | Article |
|---|---|---|
| `bash run.sh boot` | only the boot sector | Part 1 |
| `bash run.sh kernel` | the kernel and `initramfs.gz`, without GRUB | Parts 1 to 3 |
| `bash run.sh live` | the ISO as a CD | Part 4 |
| `bash run.sh usb` | the ISO as a USB stick | Part 4 |

## The files

| File | What it is | Article |
|---|---|---|
| `boot.asm` | 512 bytes that print a message | 1 |
| `my.config` | the kernel options | 1, 3, 4, 5, 6 |
| `init.c` | process number 1 and the prompt | 1, 2, 3, 5, 6 |
| `ls.c`, `hello.c` | two programs | 2 |
| `hello.go`, `hello.rs`, `hello.py`, `python.sh` | the same app in three more languages | 3 |
| `files.list`, `build.sh`, `build-kernel.sh` | pack and build | 2, 3 |
| `grub.cfg` | the menu of the ISO | 4 |
| `install.c`, `disks.c`, `fstab`, `early.cfg`, `installed.cfg` | install on a disk | 5 |
| `splash.c`, `screen.c` | the start screen | 6 |

## One difference from the articles

The articles work in `~/my-linux`. Here the scripts work in their own folder. `setup.sh` and `run.sh` are extra: they hold the commands that the articles type by hand.
