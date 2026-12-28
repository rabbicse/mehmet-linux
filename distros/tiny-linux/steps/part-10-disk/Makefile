# Part 10: the same as the scripts, but make repeats only what changed.
# Commands start with ">" here. (make normally wants a Tab, which is
# easily lost with copy and paste.)
.RECIPEPREFIX = >

# If a command fails, delete its half-finished file. "pipefail": also when
# the first command of a pipe fails.
.DELETE_ON_ERROR:
SHELL = /bin/bash
.SHELLFLAGS = -o pipefail -c

KSRC   = linux-kernel-src/linux
KOUT   = linux-kernel-src/kernel
GRUB   = /usr/lib/grub/i386-pc
ISO    = build/tiny-linux.iso

.PHONY: iso run install-run disk-run clean

# target: the files it is made from
# > how to make it        ($@ = the target, $< = the first file)
iso: $(ISO)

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

# the live system
build/iso/boot/initramfs.gz: rootfs/initramfs.list build/init build/hello build/install build/gen_init_cpio
> mkdir -p build/iso/boot/grub
> build/gen_init_cpio rootfs/initramfs.list | gzip > $@

# the installed system: the script makes rootfs.img and bootfs.img
build/iso/install/rootfs.img: scripts/build-rootfs.sh build/init build/hello build/vmlinuz rootfs/fstab iso/installed.cfg
> bash scripts/build-rootfs.sh

build/iso/install/core.img: iso/early.cfg
> mkdir -p build/iso/install
> cp $(GRUB)/boot.img build/iso/install/boot.img
> grub-mkimage -O i386-pc -o $@ -c $< -p /grub biosdisk part_gpt ext2 search search_label

$(ISO): build/vmlinuz build/iso/boot/initramfs.gz build/iso/install/rootfs.img build/iso/install/core.img iso/grub.cfg
> cp build/vmlinuz build/iso/boot/vmlinuz
> cp iso/grub.cfg build/iso/boot/grub/grub.cfg
> grub-mkrescue -o $@ build/iso

# the live system only
run: $(ISO)
> bash scripts/run.sh live

# the live system and a hard disk: type "install vda"
install-run: $(ISO)
> bash scripts/run.sh install

# the installed system, without the ISO
disk-run:
> bash scripts/run.sh disk

# delete what can be made again, but not the kernel and not your disk
clean:
> rm -rf build/iso build/rootfs build/bootfs build/init build/hello build/install build/gen_init_cpio build/initramfs.gz $(ISO)
