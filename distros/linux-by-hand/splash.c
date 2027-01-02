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
