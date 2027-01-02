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

**Part 1: process number 1** ([article](articles/tiny-linux/part-1/article.md))

- [x] Publish it: [on Medium](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-1-become-process-number-1-51fb10449de3)
- [x] Put the link to the article in the [README](README.md)

**Parts 2 to 6** are written and tested in QEMU; all are published. For each one: read it aloud once, change what does not sound like you, copy it to Medium, and add the pictures by hand.

- [x] [Part 2](articles/tiny-linux/part-2/article.md): a prompt that listens, with `ls`, `cat` and `poweroff`, [on Medium](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-2-a-prompt-that-listens-4c376f844b3a)
- [x] [Part 3](articles/tiny-linux/part-3/article.md): apps in Go, Rust and Python, and their sizes next to C, [on Medium](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-3-apps-in-go-rust-and-python-027ca1cf3e35)
- [x] [Part 4](articles/tiny-linux/part-4/article.md): GRUB, one ISO file, and a live USB stick, [on Medium](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-4-boot-it-from-a-usb-stick-9ee5c93b2719)
- [ ] Before you publish Part 4: try the USB stick on a real PC. Until now it is only tested in QEMU. It starts only with the BIOS ("Legacy" or "CSM"), not with UEFI
- [x] [Part 5](articles/tiny-linux/part-5/article.md): the installer, a modern partition table and swap, [on Medium](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-5-install-it-on-a-disk-3f287aa491bd)
- [x] [Part 6](articles/tiny-linux/part-6/article.md): a splash screen, [on Medium](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-6-add-a-splash-screen-dfe1b6f77200)
- [ ] After each new part, add links between the parts on Medium. Each `article.md` now ends with a list "The whole series": copy it into the published stories
- [ ] Add the addresses of LinkedIn, the newsletter and YouTube at the end of each article

The parts build on each other: the reader keeps one folder, `~/my-linux`. So a change in one part can break the parts after it.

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
