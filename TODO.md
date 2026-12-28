# To do

What is finished, and what comes next. **Start at the top and work down:** the tasks are in a good order.

New here? You don't need this page yet. Begin with the [Mehmet OS guide](distros/mehmet-os/README.md).

To tick a box, change `[ ]` to `[x]`.

| | Topic | Where |
|---|---|---|
| **1** | Finish Mehmet OS | [now](#1-now-finish-mehmet-os) |
| **2** | Publish the articles | [now](#2-now-publish-the-articles-on-medium) |
| **3** | Improve the Tiny Linux guide | [next](#3-next-improve-the-tiny-linux-guide) |
| **4** | Run on a real PC | [next](#4-next-run-on-a-real-pc) |
| **5** | New lessons | [later](#5-later-new-lessons-for-mehmet-linux) |

---

## 1. Now: finish Mehmet OS

[Mehmet OS](distros/mehmet-os/README.md) starts, installs itself and keeps files. It has partitions and a start screen like Ubuntu. What is left is small. Work in the folder `distros/mehmet-os`.

### Before you start

- [x] Parts 1 to 7: boot sector, kernel, `init`, ISO, installer
- [x] **Save your work.** Commit everything, also the new scripts in `distros/mehmet-os/scripts`
- [ ] Optional: [part 8, the same with `make`](distros/tiny-linux/README.md#part-8-optional-the-same-with-make). Mehmet OS has its own `Makefile`: try `make run`
- [ ] Optional: [part 9, virt-manager](distros/tiny-linux/README.md#part-9-optional-virt-manager)

### Part 10: partitions like Ubuntu

**Why:** before, everything was in one partition of 64 MB, also on a big disk. Now `/` fills the disk, and there is swap (extra memory on the disk).

- [x] Follow [part 10](distros/tiny-linux/docs/10-disk-like-ubuntu.md): copy the files, build, type `install vda`
- [x] **Finished when** `disks` shows four partitions: `grub`, `boot`, `swap` and `root`
- [x] Commit

### Part 11: a live splash screen

**Why:** you see what the system is doing when it starts and stops. Needs part 10.

- [x] Follow [part 11](distros/tiny-linux/docs/11-splash-screen.md). You compile the kernel again, because the old one cannot show pictures
- [x] A progress bar, and messages about what really happens
- [x] It fits every screen: tested from 320x200 to 5120x1440, also higher than wide
- [x] **Finished when** you see it at the start and at `poweroff`
- [ ] Optional: use your own picture: save it as `iso/splash.png` and build again
- [x] Commit and push

### Users: root and mehmet

**Why:** before, you were always root, and one wrong command could destroy the system.

- [x] You start as the normal user `mehmet`. `su` makes you root, `exit` brings you back
- [x] The kernel protects the system files from the normal user
- [ ] Later: a password for `su`
- [ ] Later: add this to the [Tiny Linux guide](distros/tiny-linux/README.md) too, as a new part. There you are still always root

### A live system like Ubuntu

**Why:** you can try Mehmet OS on a PC without changing it. A USB stick will need this too.

- [x] The menu of the ISO: try it, install it, run it from memory, or start from the hard disk
- [x] The live and the installed system come from the same files: add a program in one place, not in two
- [x] You can change everything in the live system, and it is all gone after a restart (SquashFS and OverlayFS)
- [x] The installer shows the disks and asks before it erases one
- [x] Commit and push
- [ ] Later: keep your files on the USB stick (Ubuntu calls it "persistence"). Needs USB support first: [topic 4](#4-next-run-on-a-real-pc)
- [ ] Later: add this to the [Tiny Linux guide](distros/tiny-linux/README.md) too

### Optional: programs in Rust or Go

- [ ] Write one program in Rust or Go: [step 11 of the guide](distros/mehmet-os/README.md#step-11-optional-use-rust-or-go-instead-of-c). Go needs two more kernel options

## 2. Now: publish the articles on Medium

A series named "Linux by Hand", about Tiny Linux. Each part has its own folder in `articles/tiny-linux`, with the text and the pictures. The banners for the six parts are in `articles/tiny-linux/banners`.

**Part 1: the first program** ([article](articles/tiny-linux/part-1/article.md))

- [ ] Read it aloud once, and change what does not sound like you
- [ ] Copy it to Medium and add the pictures
- [ ] Put the link to the article in the [README](README.md)

**The next parts** (each one is based on a part of the [guide](distros/tiny-linux/README.md))

- [ ] Part 2: a prompt that listens, with commands like `ls`, `cat` and `poweroff` (guide part 5)
- [ ] Part 3: apps in Go, Rust and Python, and their sizes next to C (new, not in the guide)
- [ ] Part 4: GRUB, an ISO that boots, and a live USB stick (guide part 6; the live USB stick is new)
- [ ] Part 5: the installer, a modern partition table and swap (guide parts 7 and 10)
- [ ] Part 6: a splash screen (guide part 11)

What the new things need (tested in QEMU with kernel 7.4):

- Go: `CONFIG_EPOLL` and `CONFIG_EVENTFD`. Rust: nothing extra
- Python: `CONFIG_FUTEX`, its standard library, the C libraries it uses, and `/dev/urandom`. About 28 MB of files, 11 MB in the ISO
- USB keyboard: `CONFIG_SYSFS`, `CONFIG_INPUT`, `CONFIG_HID_GENERIC`, `CONFIG_USB`, `CONFIG_USB_HID` and `CONFIG_USB_XHCI_HCD`
- Still to do before Part 4: try the USB stick on a real PC. It starts only with the BIOS ("Legacy" or "CSM"), not with UEFI

- [ ] After each new part, add links between the parts on Medium

## 3. Next: improve the Tiny Linux guide

- [x] `make` works with parts 10 and 11 too: each part brings its own `Makefile`
- [ ] Test parts 10 and 11 in virt-manager
- [x] Test the splash screen with `reboot`. `run.sh disk` starts again now, the window does not close

## 4. Next: run on a real PC

**Be careful:** `install` erases the whole disk that you name. Use an old PC with nothing important on it.

Do these in this order, because each one needs the one before it:

- [ ] **USB support in the kernel.** The kernel has no USB drivers now. So on a real PC, a USB keyboard does not work at the prompt, and the installer cannot find a USB stick
- [ ] **Test on an old PC,** from a USB stick, with "Legacy" or "CSM" switched on in the BIOS settings
- [ ] **Part 12: UEFI.** New PCs often start only with UEFI, the successor of the BIOS. This needs an EFI partition, another GRUB and more kernel options
- [ ] **Test on a new PC**

The full Mehmet Linux project needs USB and UEFI support too.

## 5. Later: new lessons for Mehmet Linux

Lessons 0 to 4 are finished: see the [Mehmet Linux README](distros/mehmet-linux/README.md).

- [ ] Lesson 5: BusyBox, a real shell and many Unix commands in one program
- [ ] Lesson 6: a kernel driver, your own code inside the kernel
- [ ] Lesson 7: ARM64, the kind of CPU in phones and the Raspberry Pi
- [ ] Lesson 8: Device Tree, a file that tells the kernel which hardware a board has
- [ ] Lesson 9: real hardware
- [ ] Lesson 10: Mehmet Linux 1.0
