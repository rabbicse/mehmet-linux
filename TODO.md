# To do

What is finished, what comes next, and ideas for later. How the folders belong together: [README](README.md#how-the-folders-are-related).

To tick a box, change `[ ]` to `[x]`.

## Now: finish mehmet-os

[mehmet-os](distros/mehmet-os) is built by hand with the [Tiny Linux guide](distros/tiny-linux/README.md).

- [x] Parts 1 to 7: boot sector, kernel, `init`, ISO, installer
- [ ] [Part 10: partitions like Ubuntu](distros/tiny-linux/docs/10-disk-like-ubuntu.md)
  - [ ] Copy the finished files and build the ISO
  - [ ] Install with `install vda`
  - [ ] Start from the disk and check with `disks`
- [ ] [Part 11: splash screen](distros/tiny-linux/docs/11-splash-screen.md) (after part 10)
  - [ ] Compile the kernel again
  - [ ] Build, install and see the picture at boot and at `poweroff`
  - [ ] Use my own picture
- [ ] Commit the new `mehmet-os` files and push them

Optional:

- [ ] [Part 8: the same with `make`](distros/tiny-linux/README.md#part-8-optional-the-same-with-make)
- [ ] [Part 9: virt-manager](distros/tiny-linux/README.md#part-9-optional-virt-manager)

## Next: improve the Tiny Linux guide

- [ ] Part 12: start with UEFI, so it can boot on new PCs (needs an EFI partition, another GRUB and more kernel options)
- [ ] Make the part 8 `Makefile` work with parts 10 and 11 (it only knows part 7)
- [ ] Test parts 10 and 11 in virt-manager
- [ ] Test the splash screen with `reboot` (only `poweroff` is tested)
- [ ] Test on a real PC, from a USB stick

## Later: new lessons for Mehmet Linux

Lessons 0 to 4 are finished. The plan is in the [Mehmet Linux README](distros/mehmet-linux/README.md).

- [ ] Lesson 5: BusyBox, a real shell and many Unix commands
- [ ] Lesson 6: a kernel driver
- [ ] Lesson 7: ARM64
- [ ] Lesson 8: Device Tree
- [ ] Lesson 9: real hardware
- [ ] Lesson 10: Mehmet Linux 1.0
- [ ] UEFI support (planned, no lesson number yet)
