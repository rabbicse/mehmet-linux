# To do

What is finished, and what comes next. **Start at the top and work down:** the tasks are in a good order.

New here? You don't need this page yet. Begin with the [Mehmet OS guide](distros/mehmet-os/README.md).

To tick a box, change `[ ]` to `[x]`.

| | Topic | Where |
|---|---|---|
| **1** | Finish Mehmet OS | [now](#1-now-finish-mehmet-os) |
| **2** | Publish the article | [now](#2-now-publish-the-article-on-medium) |
| **3** | Improve the Tiny Linux guide | [next](#3-next-improve-the-tiny-linux-guide) |
| **4** | Run on a real PC | [next](#4-next-run-on-a-real-pc) |
| **5** | New lessons | [later](#5-later-new-lessons-for-mehmet-linux) |

---

## 1. Now: finish Mehmet OS

[Mehmet OS](distros/mehmet-os/README.md) starts, installs itself and keeps files. Now it gets closer to Ubuntu. Work in the folder `distros/mehmet-os`.

### Before you start

- [x] Parts 1 to 7: boot sector, kernel, `init`, ISO, installer
- [ ] **Save your work.** Commit everything, also `scripts/build-iso.sh` and `scripts/run.sh`: these two are not in git yet. Part 10 replaces your `init.c` and `install.c`, and with a commit you can always go back
- [ ] Optional: [part 8, the same with `make`](distros/tiny-linux/README.md#part-8-optional-the-same-with-make). **Do it now or skip it:** its `Makefile` does not work after part 10
- [ ] Optional: [part 9, virt-manager](distros/tiny-linux/README.md#part-9-optional-virt-manager)

### Part 10: partitions like Ubuntu

**Why:** now everything is in one partition of 64 MB, also on a big disk. After this part, `/` fills the disk, and there is swap (extra memory on the disk).

- [ ] Follow [part 10](distros/tiny-linux/docs/10-disk-like-ubuntu.md): copy the files, build, type `install vda`
- [ ] **Finished when** `disks` shows four partitions: `grub`, `boot`, `swap` and `root`
- [ ] Commit

### Part 11: a splash screen

**Why:** a picture instead of a black screen, when the system starts and stops. Needs part 10.

- [ ] Follow [part 11](distros/tiny-linux/docs/11-splash-screen.md). You compile the kernel again, because the old one cannot show pictures
- [ ] **Finished when** you see the picture at the start and at `poweroff`
- [ ] Use your own picture: save it as `iso/splash.png` and build again
- [ ] Commit and push

### Optional: programs in Rust or Go

- [ ] Write one program in Rust or Go: [step 11 of the guide](distros/mehmet-os/README.md#step-11-optional-use-rust-or-go-instead-of-c). Go needs two more kernel options

## 2. Now: publish the article on Medium

The text and the pictures are in [articles/mehmet-os](articles/mehmet-os/article.md).

- [ ] Read it aloud once, and change what does not sound like you
- [ ] Copy it to Medium and add the pictures
- [ ] Put the link to the article in the [README](README.md)

## 3. Next: improve the Tiny Linux guide

- [ ] Make the `Makefile` of part 8 work with parts 10 and 11
- [ ] Test parts 10 and 11 in virt-manager
- [ ] Test the splash screen with `reboot` (only `poweroff` is tested). `run.sh` starts QEMU with `-no-reboot`, so there the window closes instead of starting again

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
