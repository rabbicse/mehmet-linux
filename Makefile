# =====================================================================
# Mehmet Linux - learning project build
# Run `make help` to see every command.
# =====================================================================

BUILD   := build
QEMU    := qemu-system-x86_64
NASM    := nasm
JOBS    := $(shell nproc)

KVER    := 7.3.9
KSRC    := sources/linux-$(KVER)
KOUT    := $(CURDIR)/$(BUILD)/kernel
BZIMAGE := $(KOUT)/arch/x86/boot/bzImage

L1      := $(BUILD)/lesson1.img
L2      := $(BUILD)/lesson2.img
INIT    := $(BUILD)/init
HELLO   := $(BUILD)/hello
INSTALLER := $(BUILD)/install
INITRD  := $(BUILD)/initramfs.cpio.gz
ISO     := $(BUILD)/mehmet-linux.iso
HDD     := $(BUILD)/hdd.img
HDD_MB  := 512
THEME   := iso/theme/theme.txt iso/theme/splash.png iso/theme/splash.cfg
VMX     := $(BUILD)/vmware/mehmet-linux.vmx

# Use KVM (hardware virtualisation, fast) if possible, else emulate (TCG)
ACCEL   := -accel kvm -accel tcg

# The ISO is a *hybrid* image: it boots as a CD, a USB stick or a disk.
# CD drives are legacy, so we attach it as a modern virtio disk.
DISK    = -drive file=$(ISO),format=raw,if=virtio,readonly=on

.PHONY: help all lesson1 lesson2 lesson2-term \
        kernel-source kernel-config kernel initramfs iso \
        lesson3 lesson3-term lesson3-direct vm vm-open vm-delete vmware \
        install-run hdd-run hdd-erase vm-install vm-eject splash usb \
        test disasm clean kernel-clean

help:
	@echo "Mehmet Linux - make targets"
	@echo ""
	@echo " Lesson 1  make lesson1          512-byte boot sector says hello"
	@echo " Lesson 2  make lesson2          own bootloader: 16 -> 32 -> 64-bit"
	@echo "           make lesson2-term     same, inside the terminal"
	@echo " Lesson 3  make kernel-source    download Linux $(KVER) (once)"
	@echo "           make kernel-config    tinyconfig + kernel/mehmet.config"
	@echo "           make kernel           compile the kernel (bzImage)"
	@echo "           make initramfs        compile /init, pack initramfs"
	@echo "           make iso              GRUB + kernel + initramfs -> bootable image"
	@echo "           make lesson3          boot the image (as a disk) in a QEMU window"
	@echo "           make lesson3-term     same, inside the terminal"
	@echo "           make vm               create + start the virt-manager VM"
	@echo "           make vm-open          open the VM's screen in virt-manager"
	@echo "           make vm-delete        delete the VM (keeps the ISO)"
	@echo "           make vmware           create a VMware VM for the ISO"
	@echo " Lesson 4  make install-run      boot the ISO + an empty disk; type: install vda"
	@echo "           make hdd-run          boot the installed disk only (no ISO)"
	@echo "           make hdd-erase        replace the disk with an empty one"
	@echo "           make vm-install       virt-manager VM: empty disk + ISO"
	@echo "           make vm-eject         remove the ISO from that VM after installing"
	@echo "           make usb              how to write the ISO to a live USB stick"
	@echo "           make splash           redraw the GRUB splash picture (python3-pil)"
	@echo ""
	@echo " Checks    make test             boot every lesson headless, PASS/FAIL"
	@echo "           make disasm           machine code of the boot sector"
	@echo " Cleanup   make clean            delete small build outputs"
	@echo "           make kernel-clean     delete compiled kernel objects"

all: $(L1) $(L2)

$(BUILD):
	mkdir -p $(BUILD)

# ---------------------------------------------------------------- Lesson 1
$(L1): bootloader/lesson1/boot.asm | $(BUILD)
	$(NASM) -f bin $< -o $@
	@test $$(stat -c %s $@) -eq 512 && echo "OK: $@ is exactly 512 bytes"

lesson1: $(L1)
	$(QEMU) -drive format=raw,file=$(L1) -serial stdio

# ---------------------------------------------------------------- Lesson 2
$(BUILD)/stage1.bin: bootloader/lesson2/stage1.asm bootloader/lesson2/io16.asm | $(BUILD)
	$(NASM) -f bin -I bootloader/lesson2/ $< -o $@

$(BUILD)/stage2.bin: bootloader/lesson2/stage2.asm bootloader/lesson2/io16.asm | $(BUILD)
	$(NASM) -f bin -I bootloader/lesson2/ $< -o $@

# disk image = [stage1: sector 1][stage2: sectors 2-9], padded to 1 MiB
$(L2): $(BUILD)/stage1.bin $(BUILD)/stage2.bin
	cat $^ > $@
	truncate -s 1M $@
	@echo "OK: $@ built"

lesson2: $(L2)
	$(QEMU) -drive format=raw,file=$(L2) -serial stdio

lesson2-term: $(L2)
	$(QEMU) -drive format=raw,file=$(L2) -nographic

# ---------------------------------------------------------------- Lesson 3
kernel-source:
	./scripts/get-kernel.sh $(KVER)

$(KSRC)/Makefile:
	./scripts/get-kernel.sh $(KVER)

kernel-config: $(KSRC)/Makefile
	$(MAKE) -C $(KSRC) O=$(KOUT) tinyconfig
	cd $(KOUT) && $(CURDIR)/$(KSRC)/scripts/kconfig/merge_config.sh -m .config $(CURDIR)/kernel/mehmet.config
	$(MAKE) -C $(KOUT) olddefconfig
	@echo "OK: kernel configured -> $(KOUT)/.config"

$(KOUT)/.config:
	$(MAKE) kernel-config

# KBUILD_BUILD_USER/HOST end up in /proc/version: "built by mehmet@mehmet-linux"
KBUILD_ID := KBUILD_BUILD_USER=mehmet KBUILD_BUILD_HOST=mehmet-linux

kernel: $(KOUT)/.config
	$(MAKE) -C $(KOUT) -j$(JOBS) $(KBUILD_ID) bzImage
	@echo "OK: kernel built -> $(BZIMAGE)"

$(BUILD)/gen_init_cpio: | $(BUILD) $(KSRC)/Makefile
	gcc -O2 -o $@ $(KSRC)/usr/gen_init_cpio.c

$(INIT): applications/init/init.c | $(BUILD)
	gcc -static -O2 -Wall -o $@ $<

$(HELLO): applications/hello/hello.c | $(BUILD)
	gcc -static -O2 -Wall -o $@ $<

$(INSTALLER): applications/installer/install.c | $(BUILD)
	gcc -static -O2 -Wall -o $@ $<

$(INITRD): rootfs/initramfs.list rootfs/etc/os-release rootfs/etc/hostname $(INIT) $(HELLO) $(INSTALLER) $(BUILD)/gen_init_cpio
	$(BUILD)/gen_init_cpio rootfs/initramfs.list | gzip -9 > $@
	@echo "OK: initramfs -> $@"

initramfs: $(INITRD)

$(ISO): $(BZIMAGE) $(INITRD) iso/grub.cfg iso/grub-installed.cfg $(THEME) scripts/make-install-files.sh
	./scripts/make-install-files.sh
	mkdir -p $(BUILD)/isoroot/boot/grub/fonts $(BUILD)/isoroot/boot/grub/themes/mehmet
	cp $(THEME) $(BUILD)/isoroot/boot/grub/themes/mehmet/
	cp /usr/share/grub/unicode.pf2 $(BUILD)/isoroot/boot/grub/fonts/
	cp $(BZIMAGE) $(BUILD)/isoroot/boot/vmlinuz
	cp $(INITRD) $(BUILD)/isoroot/boot/initramfs.cpio.gz
	cp iso/grub.cfg $(BUILD)/isoroot/boot/grub/grub.cfg
	grub-mkrescue -o $@ $(BUILD)/isoroot 2> $(BUILD)/grub-mkrescue.log
	@echo "OK: bootable ISO -> $@"

$(BZIMAGE):
	$(MAKE) kernel

iso: $(ISO)

lesson3: $(ISO)
	$(QEMU) $(ACCEL) -m 256M $(DISK) -serial stdio

lesson3-term: $(ISO)
	$(QEMU) $(ACCEL) -m 256M $(DISK) -nographic

# boot kernel directly, skipping GRUB (QEMU acts as the bootloader)
lesson3-direct: $(BZIMAGE) $(INITRD)
	$(QEMU) -m 256M -kernel $(BZIMAGE) -initrd $(INITRD) \
	    -append "console=ttyS0" -nographic

# virt-manager / libvirt VM with the ISO attached permanently
vm: $(ISO)
	./scripts/vm.sh create

vm-open:
	./scripts/vm.sh open

vm-delete:
	./scripts/vm.sh delete

# ---------------------------------------------- Lesson 4: install on a disk
# An empty virtual hard disk plus the ISO, like a new PC with a USB stick.
# The ISO boots first (bootindex=1): the live system, where you type
# `install vda`. The disk is listed first, so Linux names it vda.
# After installing, the ISO's menu boots the disk by default; hdd-run
# shows that the disk also boots with no ISO at all.
$(HDD): | $(BUILD)
	truncate -s $(HDD_MB)M $@
	@echo "OK: empty $(HDD_MB) MiB hard disk -> $@"

DRIVE_HDD = -drive file=$(HDD),format=raw,if=none,id=hdd -device virtio-blk-pci,drive=hdd,bootindex=2
DRIVE_ISO = -drive file=$(ISO),format=raw,if=none,id=iso,readonly=on -device virtio-blk-pci,drive=iso,bootindex=1

install-run: $(ISO) $(HDD)
	$(QEMU) $(ACCEL) -m 256M $(DRIVE_HDD) $(DRIVE_ISO) -serial stdio

hdd-run: $(HDD)
	$(QEMU) $(ACCEL) -m 256M $(DRIVE_HDD) -serial stdio

hdd-erase:
	rm -f $(HDD)
	$(MAKE) $(HDD)

vm-install: $(ISO)
	./scripts/vm.sh create-install

vm-eject:
	./scripts/vm.sh eject

splash:
	python3 scripts/make-splash.py

# The ISO is a hybrid image: written raw to a USB stick it boots as a
# live USB. This only prints the steps; it never writes to a device.
usb: $(ISO)
	@echo "Live USB: write $(CURDIR)/$(ISO) to a USB stick."
	@echo " Mouse:    GNOME Disks -> select the USB stick -> menu (...) ->"
	@echo "           Restore Disk Image -> choose the ISO -> Start Restoring"
	@echo " Terminal: lsblk   (find the stick, e.g. /dev/sdb - NOT your main disk!)"
	@echo "           sudo dd if=$(ISO) of=/dev/sdX bs=4M status=progress conv=fsync"
	@echo " Then boot the PC from USB in Legacy/CSM (BIOS) mode."

# VMware VM: BIOS firmware (our ISO has no UEFI loader), CD = our ISO,
# serial port -> build/vmware/serial.log. Open the .vmx file in VMware.
$(VMX): $(ISO)
	mkdir -p $(BUILD)/vmware
	sed -e 's#@ISO@#$(CURDIR)/$(ISO)#' -e 's#@LOG@#$(CURDIR)/$(BUILD)/vmware/serial.log#' \
	    iso/mehmet-linux.vmx.in > $@
	@echo "OK: VMware VM -> $(CURDIR)/$@"

vmware: $(VMX)
	vmplayer $(VMX) &

# ---------------------------------------------------------------- Checks
test: all
	./scripts/test-boot.sh "-drive format=raw,file=$(L1)" "Hello from Mehmet Linux!"
	./scripts/test-boot.sh "-drive format=raw,file=$(L2)" "CPU is now in 64-bit long mode"
	@if [ -f $(ISO) ]; then \
	  ./scripts/test-boot.sh "-m 256M $(DISK)" "Welcome to Mehmet's World!" 15 && \
	  ./scripts/test-boot.sh "-m 256M -device qemu-xhci -drive id=u,file=$(ISO),format=raw,if=none,readonly=on -device usb-storage,drive=u" "Welcome to Mehmet's World!" 15 && \
	  ./scripts/test-poweroff.sh $(ISO); \
	else echo "SKIP: lesson 3 (run 'make iso' first)"; fi
	@if [ -f $(ISO) ]; then ./scripts/test-install.sh $(ISO); \
	else echo "SKIP: lesson 4 install (run 'make iso' first)"; fi

disasm: all
	ndisasm -b 16 -o 0x7C00 $(BUILD)/stage1.bin | head -40

clean:
	rm -rf $(BUILD)/rootfs-disk $(BUILD)/isoroot/mehmet; rm -f $(L1) $(L2) $(BUILD)/stage1.bin $(BUILD)/stage2.bin $(INIT) $(HELLO) $(INITRD) $(ISO) $(INSTALLER) $(BUILD)/grub-early.cfg $(BUILD)/gen_init_cpio $(BUILD)/test-serial.log $(BUILD)/grub-mkrescue.log

kernel-clean:
	$(MAKE) -C $(KOUT) clean
