# Part 11: A splash screen at boot and power off

**Goal:** a picture from the first second until the prompt, and again at power off, like Ubuntu.

![The splash screen at boot](images/splash-boot.png)

**Before you start:** finish [part 10](10-disk-like-ubuntu.md).

## First, the analysis

### Who shows the picture?

Three programs run one after the other. Each one must keep the picture on the screen:

| When | Ubuntu | Mehmet Linux |
|---|---|---|
| 1. GRUB | graphics mode | graphics mode, shows `splash.png` |
| 2. The kernel starts | keeps the picture | keeps the picture (`quiet`, `gfxpayload=keep`) |
| 3. The system starts | the program Plymouth | your own program: `/bin/splash boot` |
| 4. Power off | Plymouth | `/bin/splash off` |

### What is missing now?

Until now the screen was in **text mode**: the graphics card can only draw letters. The kernel needs three new things:

| Kernel option | Why |
|---|---|
| `CONFIG_FB`, `CONFIG_FB_VESA` | the screen becomes a file, `/dev/fb0` (**framebuffer**). Write 4 bytes there, and one dot changes its colour |
| `CONFIG_FRAMEBUFFER_CONSOLE` | the kernel can draw letters on this screen, for your prompt |
| `CONFIG_FRAMEBUFFER_CONSOLE_DEFERRED_TAKEOVER` | the kernel does not clear the screen until there is text to show, so GRUB's picture stays |

So this time you do compile the kernel again.

### Which files change

| File | Change |
|---|---|
| [my.config](../steps/part-11-splash/linux-kernel-src/my.config) | the four kernel options |
| [splash.c](../steps/part-11-splash/applications/splash/splash.c) | new: shows the picture and the moving dots |
| [init.c](../steps/part-11-splash/applications/init/init.c) | starts `splash` at boot and at power off |
| [grub.cfg](../steps/part-11-splash/iso/grub.cfg), [installed.cfg](../steps/part-11-splash/iso/installed.cfg) | graphics mode and the picture |
| [initramfs.list](../steps/part-11-splash/rootfs/initramfs.list) | `splash` and its pictures for the live system |
| [make-pictures.sh](../steps/part-11-splash/scripts/make-pictures.sh) | new: draws the pictures |
| [build-kernel.sh](../steps/part-11-splash/scripts/build-kernel.sh) | new: compiles the kernel |
| [build-rootfs.sh](../steps/part-11-splash/scripts/build-rootfs.sh), [build-iso.sh](../steps/part-11-splash/scripts/build-iso.sh) | copy the new files too |

## Now do it

### Step 11.1: Install the tool that draws pictures

```bash
sudo apt install -y imagemagick fonts-dejavu-core
```

### Step 11.2: Copy the finished files

This replaces `init.c`, `my.config` and `initramfs.list`. **If you changed those yourself, keep a copy first.**

If you work in `mehmet-os`:

```bash
cp -r ../tiny-linux/steps/part-11-splash/. .
```

If you work in `tiny-linux`:

```bash
cp -r steps/part-11-splash/. .
```

### Step 11.3: Compile the kernel

This takes a few minutes. You need it only after a change in `my.config`:

```bash
bash scripts/build-kernel.sh
```

**You should see**, at the end, `Done!`.

### Step 11.4: Build the ISO

```bash
bash scripts/build-iso.sh
```

### Step 11.5: Install it again

This erases the fake disk again:

```bash
bash scripts/run.sh install
```

The GRUB menu has your picture behind it now. Wait for the prompt, then type:

```text
install vda
```

```text
poweroff
```

### Step 11.6: Look at it

```bash
bash scripts/run.sh disk
```

**You should see** the picture at once, then five moving dots with `Starting ...`, then the prompt. Now switch off:

```text
poweroff
```

![The splash screen at power off](images/splash-off.png)

`reboot` shows the same goodbye picture.

## Use your own picture

Save any picture as `iso/splash.png`. The script makes it 1024 x 768, so a picture with that shape (4:3) looks best. Leave the lower part calm: the dots and the text go there. Then:

```bash
bash scripts/build-iso.sh
```

To get the first picture back, delete yours and build again:

```bash
rm iso/splash.png
```

To change the words `Starting ...` and `Goodbye!`, change them in `scripts/make-pictures.sh`.

## How the code works

### In the GRUB menus

```text
insmod vbe                                 the graphics mode of the BIOS
set gfxmode=1024x768x32,1024x768,auto      the size, and 32 bits for each dot
set gfxpayload=keep                        give the screen to Linux as it is
background_image /grub/splash.png          the picture
set timeout_style=hidden                   no menu (press Esc to see it)
```

**Why `vbe` and not `all_video`?** Many guides use `all_video`. In QEMU, GRUB then takes a special driver for QEMU's graphics card. Our kernel does not understand the screen it gets from that driver, and the screen stays frozen on GRUB's picture.

### In `splash.c`

1. Open `/dev/fb0` and ask how big the screen is.
2. `mmap()` puts the screen into memory, like a very big array.
3. `KD_GRAPHICS` tells the kernel: no letters and no cursor now.
4. Copy the picture into the array.
5. Draw the dots again every 1/5 second. Each time, the next one is orange.
6. At boot, `KD_TEXT` gives the screen back to the prompt. At power off, the picture stays until the end.

The pictures are `.raw` files: 4 bytes for each dot and nothing else. So the program does not need to understand PNG files.

### In `init.c`

```c
    pid_t pid = splash("boot");     /* starts the picture and goes on */
    fstab(1);                       /* the real work */
    waitpid(pid, NULL, 0);          /* wait until the picture is finished */
```

`power()` does the same with `splash("off")`, while it switches swap off and unmounts `/boot`.

Your system starts in less than a second, so the 3 seconds of splash are only for the eye. To change the time, change `off ? 10 : 15` in `splash.c`. Each step is 1/5 second.

## If something goes wrong

| You see | Reason and fix |
|---|---|
| `convert: command not found` | Do step 11.1 |
| GRUB's picture stays forever, no dots | The kernel is the old one. Do steps 11.3, 11.4 and 11.5, or check `insmod vbe` |
| No picture, but the prompt works | That is normal with `qemu ... -kernel build/vmlinuz`: there is no GRUB, so there is no graphics mode. Use `bash scripts/run.sh disk` |
| The old system without a splash starts | The fake disk still has part 10. Do step 11.5 |
| You want to see the kernel's messages | Remove `quiet` in `iso/installed.cfg`, then do steps 11.4 and 11.5 |
