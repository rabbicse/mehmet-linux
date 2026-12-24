/* /bin/splash: show a picture on the whole screen, with moving dots.
 *   splash boot    /etc/boot.raw for 3 seconds, then the text comes back
 *   splash off     /etc/off.raw  for 2 seconds, and the picture stays
 *
 * The kernel gives us the screen as a file, /dev/fb0 (fb = framebuffer).
 * mmap() puts it in memory: write 4 bytes there, and one dot on the
 * screen changes its colour. */
#include <fcntl.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <linux/fb.h>
#include <linux/kd.h>

#define W 1024                  /* size of the pictures */
#define H 768
#define DOTS 5

static uint32_t picture[H][W];  /* one pixel = blue, green, red, unused */
static uint8_t *screen;
static struct fb_var_screeninfo v;
static struct fb_fix_screeninfo f;

static void pixel(int x, int y, uint32_t colour)
{
    if (x >= 0 && y >= 0 && x < (int)v.xres && y < (int)v.yres)
        *(uint32_t *)(screen + y * f.line_length + x * 4) = colour;
}

int main(int argc, char **argv)
{
    int off = argc > 1 && !strcmp(argv[1], "off");
    int fb = open("/dev/fb0", O_RDWR);
    int tty = open("/dev/tty1", O_RDWR | O_NOCTTY);
    int file = open(off ? "/etc/off.raw" : "/etc/boot.raw", O_RDONLY);
    size_t got = 0;
    ssize_t n;

    /* No graphics screen or no picture? Then there is just no splash. */
    if (fb < 0 || file < 0 || ioctl(fb, FBIOGET_VSCREENINFO, &v) < 0
        || ioctl(fb, FBIOGET_FSCREENINFO, &f) < 0 || v.bits_per_pixel != 32)
        return 1;
    while (got < sizeof picture
           && (n = read(file, (char *)picture + got, sizeof picture - got)) > 0)
        got += n;
    screen = mmap(NULL, f.smem_len, PROT_READ | PROT_WRITE, MAP_SHARED, fb, 0);
    if (screen == MAP_FAILED)
        return 1;

    ioctl(tty, KDSETMODE, KD_GRAPHICS);     /* no text and no cursor now */

    /* the picture in the middle, whatever the size of the screen is */
    int left = ((int)v.xres - W) / 2, top = ((int)v.yres - H) / 2;
    for (int y = 0; y < (int)v.yres; y++)
        for (int x = 0; x < (int)v.xres; x++) {
            int px = x - left, py = y - top;
            pixel(x, y, px >= 0 && py >= 0 && px < W && py < H
                        ? picture[py][px] : 0);
        }

    /* five dots, one of them bright: every 1/5 second the next one */
    for (int step = 0; step < (off ? 10 : 15); step++) {
        for (int d = 0; d < DOTS; d++)
            for (int y = -6; y <= 6; y++)
                for (int x = -6; x <= 6; x++)
                    if (x * x + y * y <= 36)            /* a circle */
                        pixel(left + W / 2 + (d - DOTS / 2) * 32 + x,
                              top + 600 + y,
                              d == step % DOTS ? 0xE95420 : 0x6A5A70);
        usleep(200000);
    }

    if (!off)
        ioctl(tty, KDSETMODE, KD_TEXT);     /* give the screen back */
    return 0;
}
