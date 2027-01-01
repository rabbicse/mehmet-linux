# The same as the scripts, but make repeats only what changed.
# Commands start with ">" here. (make normally wants a Tab, which is
# easily lost with copy and paste.)
.RECIPEPREFIX = >

# If a command fails, delete its half-finished file. "pipefail": also when
# the first command of a pipe fails.
.DELETE_ON_ERROR:
SHELL = /bin/bash
.SHELLFLAGS = -o pipefail -c

KSRC   = linux-kernel-src/linux
GRUB   = /usr/lib/grub/i386-pc
ISO    = build/mehmet-os-amd64.iso

.PHONY: iso run install-run disk-run clean

# target: the files it is made from
# > how to make it        ($@ = the target, $< = the first file)
iso: $(ISO)

# The colours: make iso THEME=purple
# The script runs every time, but writes theme.h only when it changed.
build/theme.h: FORCE
> bash scripts/make-theme.sh $(THEME)
FORCE:

build/init: applications/init/init.c build/theme.h
> gcc -static -O2 -Wall -Ibuild -o $@ $<
# all four hello programs. The script leaves out a language without a compiler.
build/hello: scripts/build-hello.sh $(wildcard applications/hello/hello.*)
> bash scripts/build-hello.sh
build/ls: applications/ls/ls.c
> gcc -static -O2 -Wall -o $@ $<
build/live: applications/live/live.c
> gcc -static -O2 -Wall -o $@ $<
build/install: applications/installer/install.c
> gcc -static -O2 -Wall -o $@ $<
build/splash: applications/splash/splash.c build/theme.h
> gcc -static -O2 -Wall -Ibuild -o $@ $< -lm
build/gen_init_cpio: $(KSRC)/scripts/gen_init_cpio.c
> gcc -O2 -o $@ $<

build/vmlinuz: linux-kernel-src/my.config
> bash scripts/build-kernel.sh

# The script makes all pictures. normal.raw is the last one, so when it is
# there, the others are there too.
build/normal.raw: scripts/make-pictures.sh build/theme.h $(wildcard iso/splash.png)
> bash scripts/make-pictures.sh

# the first step of the live system
build/iso/boot/initramfs.gz: rootfs/initramfs.list build/live build/install build/gen_init_cpio
> mkdir -p build/iso/boot/grub
> build/gen_init_cpio rootfs/initramfs.list | gzip > $@

# The system, for the ISO and for the hard disk. The script makes three
# files. bootfs.img is the last one.
build/iso/install/bootfs.img: scripts/build-rootfs.sh scripts/copy-python.sh build/init build/hello build/ls build/splash build/normal.raw build/vmlinuz rootfs/fstab iso/installed.cfg
> bash scripts/build-rootfs.sh

build/iso/install/core.img: iso/early.cfg
> mkdir -p build/iso/install
> cp $(GRUB)/boot.img build/iso/install/boot.img
> grub-mkimage -O i386-pc -o $@ -c $< -p /grub biosdisk part_gpt ext2 search search_label

$(ISO): build/vmlinuz build/iso/boot/initramfs.gz build/iso/install/bootfs.img build/iso/install/core.img iso/grub.cfg
> cp build/vmlinuz build/iso/boot/vmlinuz
> cp iso/grub.cfg build/iso/boot/grub/grub.cfg
> cp build/splash.png build/iso/boot/grub/splash.png
> grub-mkrescue -o $@ build/iso

# Another screen? For example: make run SCREEN=1920x1080

# start from the ISO: try it, or install it on the virtual hard disk
run: $(ISO)
> bash scripts/run.sh live $(SCREEN)

# the same
install-run: $(ISO)
> bash scripts/run.sh install $(SCREEN)

# the installed system, without the ISO
disk-run:
> bash scripts/run.sh disk $(SCREEN)

# delete what can be made again, but not the kernel and not your disk
clean:
> rm -rf build/iso build/rootfs build/bootfs build/init build/live build/hello build/hello-go build/hello-rust build/hello-py build/ls build/install build/splash build/gen_init_cpio build/initramfs.gz build/*.raw build/*.png build/theme.h build/theme-name $(ISO)
