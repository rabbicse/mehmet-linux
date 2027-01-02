# Linux by Hand, Part 6: Add a Splash Screen

### A turning ring, a progress bar and real messages, drawn dot by dot with a bit more than 100 lines of C. The last piece of your own Linux.

![Your own start screen](images/01-cover.png)

*Your own start screen*

Your computer starts. A logo appears, a small ring turns, and after a moment, the login screen is there.

**Is the ring turning because something happens? Or does it only turn so that you stay calm?**

Today, we build a start screen that tells the truth. By the end of this part, you will have:

- a **graphics mode** for your Linux
- a program that draws a **ring** and a **progress bar**, dot by dot
- **real messages**: the screen shows what the system is doing at that moment
- the same screen again when you **switch off**

![The start screen of Linux by Hand](images/02-splash.gif)

*The start screen of Linux by Hand*

This is the last part of the series. You need the folder `~/my-linux` from Part 5, and about 45 minutes. New here? Start with [Part 1](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-1-become-process-number-1-51fb10449de3).

## How do you draw on a screen without a window?

On Ubuntu, a program that wants to draw opens a window. We have no windows, no desktop and no graphics library. But we don't need them.

Until now, our screen was in **text mode**. The graphics card can only show letters in this mode, 80 in a row. In **graphics mode**, the screen is a grid of dots, and each dot has its own colour.

And here is the beautiful idea: Linux shows the whole screen as **one file**, `/dev/fb0`. The letters `fb` stand for **framebuffer**. Four bytes in this file are one dot on the screen. Write a number there, and the dot changes its colour. **That is all. A picture is just many numbers.**

## Who knows what is happening?

The screen should show real messages. But the program that draws does not know what the system is doing. Our `init` knows it. So the two must talk to each other, and for that, Linux has something that you use every day: the **pipe**. In `ls | less`, the first program writes, and the second one reads. We do the same.

![init does the work and sends messages, splash draws them](images/03-pipe.png)

*init does the work and sends messages, splash draws them*

A message is one line of text, for example `50 Starting boot`. The number is the progress in percent. The rest is the text for the screen.

## What you build today

Stay in the same folder as before. If your terminal is new, type `cd ~/my-linux` first.

```
my-linux/
├── my.config            you add lines      (Step 1)
├── grub.cfg             you add lines      (Step 2)
├── installed.cfg        you add lines      (Step 2)
├── splash.c             you type this      (Step 3)
├── screen.c             you type this      (Step 4)
├── init.c               you add lines      (Step 4)
├── disks.c              you add lines      (Step 4)
├── build.sh             you change 1 line  (Step 5)
└── ...                  the other files from Parts 1 to 5
```

The line above each box tells you what to do with it, as always: **📄 New file**, **➕ Add to the end**, **🔎 Find this line** (in `nano`, search with Ctrl+W), **▶️ Run in the terminal** of your Ubuntu, or **⌨️ Type in Linux by Hand**, which is the QEMU window.

## Step 1: Teach the kernel to draw

**➕ Add to the end of: `~/my-linux/my.config`**

```
# graphics: the screen as a file, /dev/fb0
CONFIG_FB=y
CONFIG_FB_VESA=y
# letters on this screen, 16 dots wide and 32 dots high
CONFIG_FRAMEBUFFER_CONSOLE=y
CONFIG_FONTS=y
CONFIG_FONT_TER16x32=y
```

In text mode, the graphics card knew what an `A` looks like. In graphics mode, it does not. Now the kernel must draw every letter itself, so it needs a **font**. We take a big one, because it is easy to read.

**▶️ Run in the terminal:**

```
bash build-kernel.sh
```

The kernel hardly grows this time. Mine still has 1.9 MB.

## Step 2: Ask GRUB for graphics

Our kernel cannot switch the graphics card by itself. It asks for help from the runner before it: GRUB can do it with the BIOS. We need the same two lines in both menus, for the live system and for the installed one.

**➕ Add to the end of: `~/my-linux/grub.cfg`**

```

# start Linux in graphics mode. If the first size does not work, try the next
insmod vbe
set gfxpayload=1280x800x32,1280x720x32,1024x768x32,auto
```

**➕ Add to the end of: `~/my-linux/installed.cfg`**

```

# start Linux in graphics mode. If the first size does not work, try the next
insmod vbe
set gfxpayload=1280x800x32,1280x720x32,1024x768x32,auto
```

`1280x800x32` means: 1280 dots wide, 800 dots high, and 32 bits (4 bytes) for each dot. The menu itself stays as it is. GRUB switches the mode at the last moment, when it starts the kernel.

## Step 3: Write the program that draws

**📄 New file: `~/my-linux/splash.c`**

```
/* splash.c: the start screen of Linux by Hand.
 * It reads lines like "50 Starting boot" and draws them.
 *   splash        at the start: gives the screen back at the end
 *   splash off    at power off: the last picture stays */
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <linux/fb.h>

/* our colours: 2 digits for red, 2 for green, 2 for blue */
#define DARK  0x0F1A70
#define WHITE 0xFFFFFF

static uint32_t *screen;            /* the dots of the screen */
static int width, height, line;     /* line = dots from one row to the next */

/* a colour between DARK (0) and WHITE (100) */
static uint32_t mix(int percent)
{
    uint32_t colour = 0;

    for (int shift = 0; shift <= 16; shift += 8) {
        int dark = DARK >> shift & 255, white = WHITE >> shift & 255;
        colour |= (uint32_t)(dark + (white - dark) * percent / 100) << shift;
    }
    return colour;
}

static void draw_box(int left, int top, int w, int h, uint32_t colour)
{
    for (int y = top; y < top + h; y++)
        for (int x = left; x < left + w; x++)
            screen[y * line + x] = colour;
}

static void draw_circle(int cx, int cy, int radius, uint32_t colour)
{
    for (int y = -radius; y <= radius; y++)
        for (int x = -radius; x <= radius; x++)
            if (x * x + y * y <= radius * radius)
                screen[(cy + y) * line + cx + x] = colour;
}

/* 12 circles. The brightest one moves on with every turn. */
static void draw_ring(int turn)
{
    static const int place[12][2] = {       /* in percent of the radius */
        {0, -100}, {50, -87}, {87, -50}, {100, 0}, {87, 50}, {50, 87},
        {0, 100}, {-50, 87}, {-87, 50}, {-100, 0}, {-87, -50}, {-50, -87}
    };
    int radius = height / 8;

    for (int i = 0; i < 12; i++) {
        int behind = (turn - i + 1200) % 12;    /* 0 = the brightest */
        draw_circle(width / 2 + place[i][0] * radius / 100,
                    height * 38 / 100 + place[i][1] * radius / 100,
                    radius / 8, mix(100 - behind * 8));
    }
}

static void draw_bar(int percent)
{
    int w = width * 3 / 10, left = (width - w) / 2, top = height * 72 / 100;

    draw_box(left, top, w, 12, mix(25));
    draw_box(left, top, w * percent / 100, 12, WHITE);
}

/* The kernel can draw letters, so we let it do that.
 * row is in percent of the screen: 0 = top, 100 = bottom */
static void draw_text(int row, const char *text)
{
    struct winsize size;                    /* the screen, in letters */

    ioctl(1, TIOCGWINSZ, &size);
    printf("\033[%d;1H\033[2K\033[%dG\033[97m%s\033[0m", size.ws_row * row / 100,
           (int)(size.ws_col - strlen(text)) / 2 + 1, text);
    fflush(stdout);
}

int main(int count, char **word)
{
    int off = count > 1 && !strcmp(word[1], "off");
    int file = open("/dev/fb0", O_RDWR), before = 0, turn = 0;
    struct fb_var_screeninfo var;
    struct fb_fix_screeninfo fix;
    char message[100];

    if (file < 0 || ioctl(file, FBIOGET_VSCREENINFO, &var) < 0
                 || ioctl(file, FBIOGET_FSCREENINFO, &fix) < 0
                 || var.bits_per_pixel != 32)
        return 1;                           /* no graphics: draw nothing */
    width = var.xres;
    height = var.yres;
    line = fix.line_length / 4;

    /* put the file into memory: now the screen is a big array */
    screen = mmap(NULL, fix.smem_len, PROT_READ | PROT_WRITE, MAP_SHARED, file, 0);
    if (screen == MAP_FAILED)
        return 1;

    /* hide the cursor, make "black" dark blue, and clear the screen */
    printf("\033[?25l\033]P0%06X\033[2J", DARK);
    fflush(stdout);
    draw_box(0, 0, width, height, DARK);
    draw_text(66, "LINUX BY HAND");

    while (fgets(message, sizeof message, stdin)) {
        char *text = strchr(message, ' ');
        int percent = atoi(message);

        message[strcspn(message, "\n")] = '\0';
        draw_text(82, text ? text + 1 : "");
        for (int step = 1; step <= 12; step++) {    /* 12 small steps */
            draw_ring(turn++);
            draw_bar(before + (percent - before) * step / 12);
            usleep(50000);
        }
        before = percent;
    }

    if (!off)       /* normal colours, clear the screen, show the cursor */
        printf("\033]R\033[2J\033[H\033[?25h");
    return 0;
}
```

Read it from the bottom to the top, like the other programs.

**The most important line is `mmap`.** It connects the file `/dev/fb0` with our memory. After that, `screen` is a normal array in C, and `screen[0] = 0xFFFFFF` makes the first dot in the top left corner white. There is no other magic in this file.

**A box** is two loops: for each row, for each dot in the row. **A circle** is the same, with one question more: is this dot close enough to the middle? You may remember `x² + y² = r²` from school. Here it is, at work.

**The ring** does not really turn. The 12 circles never move. Only their brightness changes, 20 times in a second, and your eyes make a movement out of it.

**The letters** are the job of the kernel. The strange texts with `\033[` are orders for the terminal: go to this row, clear the line, change a colour. Every terminal understands them, also the one on your Ubuntu.

**✅ New in your folder:** `splash.c`.

## Step 4: Let init talk

Now the other end of the pipe. These three functions start the splash screen, send a message, and close it.

**📄 New file: `~/my-linux/screen.c`**

```
/* screen.c: init starts /bin/splash and sends it messages */
#include <stdio.h>
#include <unistd.h>
#include <sys/wait.h>

static FILE *splash;                /* our end of the pipe */

/* mode is "start" or "off" */
void start_splash(const char *mode)
{
    int end[2];

    if (access("/dev/fb0", F_OK) < 0 || pipe(end) < 0)
        return;                     /* no graphics: work without a picture */
    if (fork() == 0) {
        dup2(end[0], 0);            /* the pipe becomes its keyboard */
        close(end[0]);
        close(end[1]);
        execl("/bin/splash", "splash", mode, NULL);
        _exit(1);
    }
    close(end[0]);
    splash = fdopen(end[1], "w");
}

void say(int percent, const char *what, const char *name)
{
    if (splash)
        fprintf(splash, "%d %s %s\n", percent, what, name);
    else
        printf("%s %s\n", what, name);
}

void stop_splash(void)
{
    if (!splash)
        return;
    fclose(splash);                 /* splash sees the end, and stops */
    splash = NULL;
    wait(NULL);
}
```

You know `fork` and `exec` from Part 2. New is `pipe()`. It gives us two ends: what goes into one comes out of the other. The line with `dup2` connects one end to the input of `splash`. So `splash` believes that someone types the messages on a keyboard.

And if there is no graphics mode? Then `say` simply prints the message as text. **A start screen must never be the reason that a computer does not start.**

Now use these functions. There are five small changes.

**1. The names of the new functions,** in `init.c`:

**🔎 Find this line in: `~/my-linux/init.c`**

```
void unmount_disks(void);
```

**➕ Add below it:**

```
void start_splash(const char *mode);    /* and these are in screen.c */
void say(int percent, const char *what, const char *name);
void stop_splash(void);
```

**2. At the start:**

**🔎 Find this line in: `~/my-linux/init.c`**

```
    mount_disks();
```

**✏️ Change it to:**

```
    start_splash("start");
    say(20, "Starting", "Linux");
    mount_disks();
    say(100, "Welcome!", "");
    stop_splash();
```

**3. At power off and reboot:**

**🔎 Find this line in: `~/my-linux/init.c`**

```
    unmount_disks();
```

**✏️ Change it to:**

```
    start_splash("off");
    say(20, "Saving", "your files");
    unmount_disks();
    say(100, "Goodbye!", "");
    stop_splash();
```

**4. In `disks.c`,** the name of the function `say`:

**🔎 Find this line in: `~/my-linux/disks.c`**

```
#include <sys/swap.h>
```

**➕ Add below it:**

```

void say(int percent, const char *what, const char *name);  /* in screen.c */
```

**5. And the real messages.** In Part 5, this line printed them as text. Now it sends them to the screen:

**🔎 Find this line in: `~/my-linux/disks.c`**

```
        printf("%s %s\n", start ? "Starting" : "Stopping", what);
```

**✏️ Change it to:**

```
        say(strcmp(type, "swap") ? 50 : 80, start ? "Starting" : "Stopping", what);
```

**✅ New in your folder:** `screen.c`.

## Step 5: Build and install

The build script needs the two new files.

**🔎 Find this line in: `~/my-linux/build.sh`**

```
gcc -static -O2 -s -Wall -o system/init init.c disks.c
```

**✏️ Change it to:**

```
gcc -static -O2 -s -Wall -o system/init init.c disks.c screen.c
gcc -static -O2 -s -Wall -o system/bin/splash splash.c
```

**▶️ Run in the terminal:**

```
bash build.sh
```

Now install the new version. **This erases the virtual disk again,** also your note from Part 5.

**▶️ Run in the terminal:**

```
qemu-system-x86_64 -m 512M -drive format=raw,if=virtio,file=disk.img \
  -cdrom linux-by-hand.iso -boot d
```

You already see the ring here, in the live system. But it is short, because a live system has no disks to start.

**⌨️ Type in Linux by Hand:**

```
install vda
yes
poweroff
```

## Step 6: Enjoy it

**▶️ Run in the terminal:**

```
qemu-system-x86_64 -m 512M -drive format=raw,if=virtio,file=disk.img
```

After the menu, the screen turns blue. The ring starts to turn, and you can read what the system does: `Starting Linux`, `Starting boot`, `Starting swap`, `Welcome!`. Then your prompt is there, in big letters.

**⌨️ Type in Linux by Hand:**

```
info
hello-rust
poweroff
```

![The same screen when you switch off](images/04-power-off.png)

*The same screen when you switch off*

**These messages are real.** `init` sends each one just before it does the work. If one step hangs, the ring stops at its message, and you know where to look.

One honest note: the real work takes only a moment, much too fast to read. So `splash` shows each message for a bit more than half a second. Our start screen tells the truth, but it tells it slowly.

## If something goes wrong

- **No picture, but the prompt works:** Linux is still in text mode. Check `insmod vbe` and `gfxpayload` in both menu files, build again, and install again.
- **The screen stays black, and nothing comes:** the kernel cannot draw in graphics mode. Check the new lines in `my.config`, and run `bash build-kernel.sh`.
- **The old system without a ring starts:** the disk still has the version from Part 5. Do the installation in Step 5 again.
- **`undefined reference to 'say'`:** the file `screen.c` is missing in the line of `build.sh` that you changed.
- **No picture when you start with `-kernel`:** that is normal. Without GRUB, nobody switches to graphics mode.

## You did it

Let's look back for a moment. Six parts ago, you had an empty folder. Now you have:

- a **boot sector** that you wrote byte by byte
- a **kernel** that you configured and compiled
- **process number 1**, with your own shell and your own commands
- apps in **C, Go, Rust and Python**
- an **ISO file** that starts from a CD or a USB stick
- an **installer** with a modern partition table, GRUB and swap
- a **start screen** that you drew yourself

And at the beginning of the series, there was this sentence: *an operating system is not magic. It is a chain of small programs.* Now you know that it is true, because you have written the chain.

## Four things to remember

- The screen is a file. Four bytes are one dot, and a picture is many numbers.
- A pipe connects two programs. One writes, the other one reads, and neither needs to know how the other one works.
- GRUB chooses the graphics mode, and the kernel keeps it.
- **Decoration must never stop the work.** Without graphics, the system starts anyway.

## Your turn: make it yours

Change the colour `DARK`, and write your own name in place of `LINUX BY HAND`. Can you turn the ring in the other direction? Can you draw a square, a wave, or your first letter?

**Show me a picture of your start screen in the comments.** I would love to see a whole collection of them.

## Where to go from here

The series ends here, but your system does not have to. Some ideas, from easy to hard:

- **More commands:** `cd`, `cp`, `rm`, or a small text editor.
- **Users:** a normal user who cannot destroy the system, and a password for `root`.
- **BusyBox:** hundreds of Unix commands in one small program.
- **Network:** a driver, an address, and then a small web server in Go.
- **UEFI:** start on new PCs without the old BIOS way.

The complete guide and all the code are free on GitHub: https://github.com/rabbicse/mehmet-linux. There you also find a bigger system that I made in the same way, with normal users and with a live system that works like Ubuntu's.

**Which one would you like to read about next?** Tell me in the comments. If many people want the same topic, I will write about it.

## 📚 The whole series

- [Part 1: Become Process Number 1](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-1-become-process-number-1-51fb10449de3)
- [Part 2: A Prompt That Listens](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-2-a-prompt-that-listens-4c376f844b3a)
- [Part 3: Apps in Go, Rust and Python](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-3-apps-in-go-rust-and-python-027ca1cf3e35)
- [Part 4: Boot It from a USB Stick](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-4-boot-it-from-a-usb-stick-9ee5c93b2719)
- [Part 5: Install It on a Disk](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-5-install-it-on-a-disk-3f287aa491bd)
- Part 6: Add a Splash Screen (you are here)

## 🙌 Thanks for Reading!

This was the last part of the **"Linux by Hand"** series, where we built a small, complete Linux system from scratch: from the first 512 bytes to a system that installs itself on a disk.

If you enjoyed it, **follow me** for more content on software architecture, AI, Machine Learning, Python, Java, .NET, Golang, DevOps and CI/CD, Linux, cloud-native development and event-driven systems.

Your 👏 claps, comments, and shares help keep this knowledge flowing to the community!

## 📌 Let's Connect

💼 [LinkedIn](https://www.linkedin.com/in/mehedicse/)

💻 [GitHub](https://github.com/rabbicse)

📰 Newsletter — Stay updated with fresh content & insights

🎥 [YouTube](https://www.youtube.com/@TechWithMehediHasan) — Tutorials & architecture deep dives

💬 **Have feedback, questions, or topic suggestions?** Drop a comment — I'd love to hear from you.

🚀 **Let's keep building, one small program at a time!**
