# Part 11: A splash screen at boot and power off

**Goal:** a live start screen, like Ubuntu. A ring turns, a bar shows the progress, and a message says what the system is doing. It fits every screen, and you see it again at power off.

![The splash screen at boot](images/splash-boot.png)

**Before you start:** finish [part 10](10-disk-like-ubuntu.md).

## First, the analysis

### Who shows the picture?

Three programs run one after the other. Each one must keep the picture on the screen:

| When | Ubuntu | Mehmet Linux |
|---|---|---|
| 1. GRUB | graphics mode | graphics mode, shows the background |
| 2. The kernel starts | keeps the picture | keeps the picture (`quiet`, `gfxpayload=keep`) |
| 3. The system starts | the program Plymouth | your own program: `/bin/splash boot` draws the rest on it |
| 4. Power off | Plymouth | `/bin/splash off` |

### What is missing now?

Until now the screen was in **text mode**: the graphics card can only draw letters. The kernel needs three new things:

| Kernel option | Why |
|---|---|
| `CONFIG_FB`, `CONFIG_FB_VESA` | the screen becomes a file, `/dev/fb0` (**framebuffer**). Write 4 bytes there, and one dot changes its colour |
| `CONFIG_FRAMEBUFFER_CONSOLE` | the kernel can draw letters on this screen, for your prompt |
| `CONFIG_FRAMEBUFFER_CONSOLE_DEFERRED_TAKEOVER` | the kernel does not clear the screen until there is text to show, so GRUB's picture stays |

So this time you do compile the kernel again.

### How can the messages be real?

A picture with a moving dot is easy, but it only pretends. We want to show what really happens. So two programs work together:

```mermaid
flowchart LR
    I["/init<br/>does the work"] -->|"55 Mounting /boot"| P(["pipe"]) --> S["/bin/splash<br/>draws"] --> F["/dev/fb0<br/>the screen"]
```

A **pipe** connects two programs: what one writes, the other one reads. You know it from the terminal: `ls | less`.

### How can it fit every screen?

| Problem | Solution |
|---|---|
| Every screen has another size | GRUB chooses the best size for this screen (`gfxmode=auto`), and `splash` asks the kernel how big it is |
| Text in a picture gets blurred or cut off | the text is not in the picture. `splash` draws it, in the right size |
| 4:3, 16:9 or higher than wide? | we plan the drawing on a sheet of 720 x 768 units, and make this sheet as big as the screen allows |
| Black borders around the background | the background fills the whole screen. What does not fit is cut off |

![The same program on three screens](images/splash-sizes.png)

### Which files change

| File | Change |
|---|---|
| [my.config](../steps/part-11-splash/linux-kernel-src/my.config) | the kernel options for graphics, and big letters for very large screens |
| [splash.c](../steps/part-11-splash/applications/splash/splash.c) | new: draws the ring, the bar and the messages |
| [init.c](../steps/part-11-splash/applications/init/init.c) | starts `splash` at boot and at power off, and tells it what happens |
| [grub.cfg](../steps/part-11-splash/iso/grub.cfg), [installed.cfg](../steps/part-11-splash/iso/installed.cfg) | graphics mode and the picture |
| [initramfs.list](../steps/part-11-splash/rootfs/initramfs.list) | `splash`, its background and its letters for the live system |
| [make-pictures.sh](../steps/part-11-splash/scripts/make-pictures.sh) | new: makes the background and the letters |
| [build-kernel.sh](../steps/part-11-splash/scripts/build-kernel.sh) | new: compiles the kernel |
| [build-rootfs.sh](../steps/part-11-splash/scripts/build-rootfs.sh), [build-iso.sh](../steps/part-11-splash/scripts/build-iso.sh) | copy the new files too |
| [run.sh](../steps/part-11-splash/scripts/run.sh) | you can choose the size of the screen, and `reboot` really starts again |
| [Makefile](../steps/part-11-splash/Makefile) | only for `make` (part 8): knows the new files |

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

First you see only the background: GRUB is loading the kernel. In QEMU this takes a few seconds. Then **you should see** the ring, the bar and these messages:

```text
Started Linux 7.4.0-mylinux
Mounting /boot
Switching on swap
Starting the prompt
Welcome!
```

Then the prompt comes. Now switch off:

```text
poweroff
```

![The splash screen at power off](images/splash-off.png)

`reboot` shows `Restarting ...` and starts again.

### Step 11.7: Try other screens

Add a size to the command. For example a wide one, and an old one:

```bash
bash scripts/run.sh disk 1920x1080
```

```bash
bash scripts/run.sh disk 1024x768
```

**You should see** the same start screen, always complete and in the middle.

## Make it your own

**The title:** change this line near the top of `applications/splash/splash.c`:

```c
#define TITLE   "MEHMET LINUX"
```

The title and the messages can have only English letters, numbers and signs.

**The line under the title:** change `TAGLINE` at the top of `scripts/make-pictures.sh`. This line is a picture, so it can be in any language. [Mehmet OS](../../mehmet-os/scripts/make-pictures.sh) shows how to do it in Bangla.

**The sign in the ring:** it is not a letter from a font. The program draws a line from corner to corner. The corners are in `sign`, a bit lower in the file:

```c
static const float sign[][2] = {
    { -36,  36 },               /* M: start at the bottom left */
    { -36, -34 },
    {   0,  12 },
    {  36, -34 },
    {  36,  36 },
};
```

The first number goes from left to right, the second one from top to bottom, and `0, 0` is the middle. Delete the third line and the last two, put `{  36,  36 },` and `{  36, -34 },` there, and you have an **N**.

**The colours:** `WHITE`, `ICE`, `CYAN`, `BLUE` and `SHADE` are also near the top. `0x2F6BFF` means red `2F`, green `6B`, blue `FF`. The background has its own colours, in `scripts/make-pictures.sh`.

Two rules help to choose good colours. Use only a few colours that are close to each other, for example deep blue, light blue and cyan. And keep the background much darker than everything on it: then the text is easy to read on every screen.

**The background:** save any picture as `iso/splash.png`. The script cuts it to 16:9 and makes it a little darker, so that white text is easy to read. To get the blue one back, delete yours:

```bash
rm iso/splash.png
```

After each change, build again. To see it on the hard disk, install again too (step 11.5):

```bash
bash scripts/build-iso.sh
```

## Do you like `make` better?

Step 11.2 also copied a new `Makefile`. `make iso` does steps 11.3 and 11.4 together: `my.config` is new, so it compiles the kernel too, but only once. `make install-run` and `make disk-run` start the system, like in [part 10](10-disk-like-ubuntu.md#do-you-like-make-better). To choose a screen:

```bash
make disk-run SCREEN=1920x1080
```

`make` sees when a file is new or changed, but not when you delete one. So after `rm iso/splash.png`, do `make clean` first.

## How the code works

### In the GRUB menus

```text
insmod vbe                                 the graphics mode of the BIOS
set gfxmode=auto,1024x768x32,1024x768      the best size for this screen. If that fails: 1024x768
set gfxpayload=keep                        give the screen to Linux as it is
background_image /grub/splash.png          the background
set timeout_style=hidden                   no menu (press Esc to see it)
```

**Why `vbe` and not `all_video`?** Many guides use `all_video`. In QEMU, GRUB then takes a special driver for QEMU's graphics card. Our kernel does not understand the screen it gets from that driver, and the screen stays frozen on GRUB's picture.

### In `splash.c`

1. Open `/dev/fb0` and ask how big the screen is.
2. `mmap()` puts the screen into memory, like a very big array.
3. `KD_GRAPHICS` tells the kernel: no letters and no cursor now.
4. Draw the background, then everything that does not move.
5. About 20 times per second: is there a new message? Then draw the ring and the bar a little further.
6. When `init` closes the pipe: go to 100% and stop. At boot, `KD_TEXT` gives the screen back to the prompt. At power off, the last picture stays.

| Function | What it does |
|---|---|
| `X()`, `Y()` | from the planned sheet to the real screen. **This is why it fits everywhere** |
| `draw_background()` | makes the background as big as the screen |
| `draw_text()` | writes a text with the letters from `bold.raw` or `normal.raw` |
| `draw_shape()` | draws one letter, or the line under the title, in any size |
| `draw_sign()` | draws the sign in the ring |
| `draw_ring()`, `draw_bar()` | the two moving parts |
| `read_message()` | reads one line from `init`, for example `55 Mounting /boot` |
| `show()` | copies the finished drawing to the screen |

**Why draw first and copy later?** If we drew directly on the screen, you would see it flicker.

The `.raw` files have no compression, only the dots. So the program does not need to understand PNG files or fonts.

### In `init.c`

```c
    splash_start("boot");                   /* starts /bin/splash with a pipe */
    say(20, "Started Linux", u.release);    /* 20 = percent */
    fstab(1);                               /* the real work. It calls say() too */
    say(100, "Welcome!", "");
    splash_end();                           /* closes the pipe and waits */
```

(Shorter here than in the file.) `power()` does the same with `splash_start("off")`, while it saves your files, unmounts `/boot` and switches swap off.

**Want your own message?** Put a `say()` between `splash_start()` and `splash_end()`.

**Is it slower now?** Yes, by about 3 seconds. The work takes less than a second, but then nobody could read the messages. So each one stays for at least half a second. To change that, look for `now + 0.5f` in `splash.c`.

## If something goes wrong

| You see | Reason and fix |
|---|---|
| `The program convert is missing` | Do step 11.1 |
| The blue background stays forever, no ring | The kernel is the old one. Do steps 11.3, 11.4 and 11.5, or check `insmod vbe` |
| No picture, but the prompt works | That is normal with `qemu ... -kernel build/vmlinuz`: there is no GRUB, so there is no graphics mode. Use `bash scripts/run.sh disk` |
| `Cannot find PARTLABEL=...` on the start screen | The disk has no partition with this name. Compare `rootfs/fstab` with `install.c` |
| The start screen stops at one message | That step hangs. The message tells you where to look |
| The old system without a splash starts | The fake disk still has part 10. Do step 11.5 |
| You want to see the kernel's messages | Remove `quiet` in `iso/installed.cfg`, then do steps 11.4 and 11.5 |
