/* /bin/splash: a moving start screen that tells what the system is doing.
 *   splash boot    at the start: gives the screen back when it is finished
 *   splash off     at power off: the last picture stays
 *
 * /init tells us what happens. It writes lines like this to our input:
 *   55 Mounting /boot
 * 55 is the progress in percent, the rest is the message on the screen.
 * When /init closes our input, we go to 100% and stop.
 *
 * The kernel gives us the screen as a file, /dev/fb0 (fb = framebuffer).
 * mmap() puts it in memory: write there, and dots change their colour. */
#include <fcntl.h>
#include <math.h>
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <linux/fb.h>
#include <linux/kd.h>

#define TITLE   "MEHMET OS"

/* The colours: red, green, blue. They come from a theme, themes/NAME.theme.
 * scripts/make-theme.sh turns the theme into theme.h. The background is
 * much darker than these, so everything is easy to see. */
#include "theme.h"
#define WHITE  0xFFFFFF         /* title, messages, and the empty ring and bar */
#define PALE   THEME_PALE       /* small text */
#define LIGHT  THEME_LIGHT      /* the bright end of the ring and the bar */
#define DARK   THEME_DARK       /* the dark end */
#define SHADE  THEME_SHADE      /* the shadow where the sign is folded */

/* The sign inside the ring: a band that is folded at every corner.
 * Each line is one corner: x and y, from the middle of the ring. Other
 * corners give another letter. */
static const float sign[][2] = {
    { -36,  36 },               /* M: start at the bottom left */
    { -36, -34 },
    {   0,  12 },
    {  36, -34 },
    {  36,  36 },
};
#define CORNERS (int)(sizeof sign / sizeof sign[0])

/* The files that scripts/make-pictures.sh makes. Same numbers there! */
/* One background picture for each shape of screen. We take the closest. */
static const int backs[][2] = {
    { 1280,  960 },             /* 4:3 */
    { 1920, 1200 },             /* 16:10 */
    { 1920, 1080 },             /* 16:9 */
    { 2560, 1080 },             /* very wide */
};
#define BACKS (int)(sizeof backs / sizeof backs[0])
static int BACK_W, BACK_H;      /* the size of the one we took */
#define CELL_W 128              /* one letter of a font */
#define CELL_H 160
struct font { uint8_t dot[95][CELL_H][CELL_W]; };   /* letters 32 to 126 */
#define LINE_W 1400             /* a line under the title: one picture, */
#define LINE_H 160              /* so it can be in any language */

static const uint32_t *picture;
static const struct font *bold, *normal;
static const uint8_t *name, *tagline;

/* the screen */
static uint8_t *screen;
static struct fb_var_screeninfo v;
static struct fb_fix_screeninfo f;
static int width, height;

/* Three sheets of paper, each as big as the screen. We draw on them and
 * copy the result to the screen, so nobody sees a half-finished drawing. */
static uint32_t *back;          /* the background only */
static uint32_t *still;         /* + everything that does not move */
static uint32_t *frame;         /* + the ring and the bar */

/* ---- any screen size ----
 * We plan the drawing on a sheet of 720 x 768 units. X() and Y() put it in
 * the middle of the real screen, as big as possible. So it always fits:
 * 4:3, 16:9, very wide, or higher than wide. x = 0 is the middle, y = 0
 * is the top of the sheet. */
#define SHEET_W 720.0f
#define SHEET_H 768.0f
static float unit;              /* 1 unit = this many dots */
static float X(float x) { return width  / 2.0f + x * unit; }
static float Y(float y) { return height / 2.0f + (y - SHEET_H / 2) * unit; }

/* ---- what /init told us ---- */
static float target;            /* progress in percent */
static char message[100];

/* ---- drawing ----
 * Computers are fast with whole numbers. So where we do something for
 * every dot of the screen, we do not count from 0 to 1, but 0 to 256. */

/* mix two colours: a=0 gives "from", a=256 gives "to" */
static inline uint32_t mix256(uint32_t from, uint32_t to, uint32_t a)
{
    uint32_t red_blue = (from & 0xFF00FF) * (256 - a) + (to & 0xFF00FF) * a;
    uint32_t green    = (from & 0x00FF00) * (256 - a) + (to & 0x00FF00) * a;

    return (red_blue >> 8 & 0xFF00FF) | (green >> 8 & 0x00FF00);
}

/* the same with a from 0 to 1 */
static uint32_t mix(uint32_t from, uint32_t to, float a)
{
    return mix256(from, to, a <= 0 ? 0 : a >= 1 ? 256 : a * 256);
}

/* paint one dot. a = how much colour: at an edge less than 1, that makes
 * round shapes smooth */
static void dot(uint32_t *sheet, int x, int y, uint32_t colour, float a)
{
    if (a > 0 && x >= 0 && y >= 0 && x < width && y < height)
        sheet[y * width + x] = mix(sheet[y * width + x], colour, a);
}

/* Which dot of the picture belongs to dot i of the screen? (times 256) */
static int place(int i, int screen_size, int picture_size, float zoom)
{
    int p = ((i + 0.5f - screen_size / 2.0f) / zoom + picture_size / 2.0f - 0.5f) * 256;

    return p < 0 ? 0 : p > (picture_size - 1) * 256 - 1 ? (picture_size - 1) * 256 - 1 : p;
}

/* Fill the whole screen with the picture and keep its shape. What does
 * not fit is cut off at the sides, or at the top and bottom. */
static void draw_background(void)
{
    float zoom = fmaxf((float)width / BACK_W, (float)height / BACK_H);
    int *column = malloc(width * sizeof *column);

    if (!column)
        return;
    for (int x = 0; x < width; x++)
        column[x] = place(x, width, BACK_W, zoom);

    for (int y = 0; y < height; y++) {
        int py = place(y, height, BACK_H, zoom);
        const uint32_t *line = picture + (py >> 8) * BACK_W;
        uint32_t *to = back + (size_t)y * width;

        for (int x = 0; x < width; x++) {
            const uint32_t *p = line + (column[x] >> 8);
            int a = column[x] & 255;

            to[x] = mix256(mix256(p[0],      p[1],          a),    /* the 4 */
                           mix256(p[BACK_W], p[BACK_W + 1], a),    /* nearest */
                           py & 255);                              /* dots */
        }
    }
    free(column);
}

/* the last column of a letter that has ink */
static int letter_width(const struct font *font, int c)
{
    for (int x = CELL_W - 1; x > 0; x--)
        for (int y = 0; y < CELL_H; y++)
            if (font->dot[c][y][x] > 40)
                return x + 9;
    return 36;                              /* the space */
}

/* A shape is a small picture with only "how much ink" for each dot, from
 * 0 to 255: one letter of a font, or a line under the title. */
struct shape { const uint8_t *dot; int w, h; };

/* How much ink there is at one place of a shape. x and y are 256 times
 * bigger, so there are places between the dots. */
static int ink(struct shape s, int x, int y)
{
    int x0 = x >> 8, y0 = y >> 8;
    const uint8_t *p;

    if (x < 0 || y < 0 || x0 > s.w - 2 || y0 > s.h - 2)
        return 0;
    p = s.dot + y0 * s.w + x0;
    x &= 255;
    y &= 255;
    return ((p[0]   * (256 - x) + p[1]       * x) * (256 - y)
          + (p[s.w] * (256 - x) + p[s.w + 1] * x) * y) >> 16;
}

/* Draw the first "w" columns of a shape. zoom = its size on the screen.
 * Shapes are big, so they stay sharp on a big screen. */
static void draw_shape(uint32_t *sheet, struct shape s, int w,
                       float left, float top, float zoom, uint32_t colour)
{
    int n = ceilf(1 / zoom);                /* look at n x n places per dot */
    int step = 256 / (zoom * n);            /* from one place to the next */

    for (int py = floorf(top); py < top + s.h * zoom; py++) {
        int y0 = (py - top) / zoom * 256 + step / 2 - 128;

        for (int px = floorf(left); px < left + w * zoom; px++) {
            int x0 = (px - left) / zoom * 256 + step / 2 - 128;
            int sum = 0;

            for (int i = 0; i < n; i++)
                for (int j = 0; j < n; j++)
                    sum += ink(s, x0 + j * step, y0 + i * step);
            if (sum)
                dot(sheet, px, py, colour, sum / (255.0f * n * n));
        }
    }
}

/* Write a text with its middle at (x, y). size = height in units. */
static void draw_text(uint32_t *sheet, const struct font *font, const char *text,
                      float x, float y, float size, float gap, uint32_t colour)
{
    float total = 0, zoom, left;

    for (const char *t = text; *t; t++)
        total += letter_width(font, (*t - 32) % 95) + gap;
    if (total * size / CELL_H > SHEET_W - 40)   /* too long? then smaller */
        size = (SHEET_W - 40) * CELL_H / total;
    zoom = size * unit / CELL_H;
    left = X(x) - (total - gap) * zoom / 2;

    for (; *text; text++) {
        int c = (*text - 32) % 95;
        int w = letter_width(font, c);
        struct shape letter = { font->dot[c][0], CELL_W, CELL_H };

        draw_shape(sheet, letter, w, left, Y(y) - size * unit / 2, zoom, colour);
        left += (w + gap) * zoom;
    }
}

/* A line under the title, with its middle at y. size = height in units. */
static void draw_line(uint32_t *sheet, const uint8_t *line, float y, float size,
                      uint32_t colour)
{
    struct shape s = { line, LINE_W, LINE_H };
    float zoom = size * unit / LINE_H;

    draw_shape(sheet, s, LINE_W, X(0) - LINE_W * zoom / 2, Y(y) - LINE_H * zoom / 2,
               zoom, colour);
}

/* The ring around the sign. turn < 0: the whole ring, faint.
 * Else: a tail of light that ends at the angle "turn". */
#define RING_X 0
#define RING_Y 226
#define RING_R 84
static void draw_ring(uint32_t *sheet, float turn)
{
    float cx = X(RING_X), cy = Y(RING_Y), r = RING_R * unit;
    float thick = fmaxf(3 * unit, 1);
    int inside = fmaxf(r - thick - 2, 0), outside = r + thick + 2;

    for (int y = cy - r - thick - 1; y <= cy + r + thick + 1; y++)
        for (int x = cx - r - thick - 1; x <= cx + r + thick + 1; x++) {
            int dx = x - (int)cx, dy = y - (int)cy, d = dx * dx + dy * dy;
            float away, a;

            if (d < (inside - 1) * (inside - 1) || d > (outside + 1) * (outside + 1))
                continue;                   /* surely not on the ring */
            away = fabsf(hypotf(x - cx, y - cy) - r);       /* from the line */
            a = fminf(thick - away + 0.5f, 1);
            if (a <= 0)
                continue;
            if (turn < 0) {
                dot(sheet, x, y, WHITE, a * 0.13f);
            } else {
                float behind = (turn - atan2f(y - cy, x - cx)) / (2 * (float)M_PI);

                behind -= floorf(behind);           /* 0 = head, 1 = end */
                dot(sheet, x, y, mix(LIGHT, DARK, behind * 1.5f),
                    a * fmaxf(1 - behind * 1.4f, 0));
            }
        }
}

/* The sign in the ring: one thick line from each corner to the next. The
 * first and the last line are white and get darker at the fold. The lines
 * between them are coloured and lie on top. So it looks like a folded band. */
static void draw_sign(uint32_t *sheet)
{
    float thick = fmaxf(9.5f * unit, 1);            /* half of the band */

    for (int k = 0; k < CORNERS - 1; k++) {
        int i = (k + CORNERS - 2) % (CORNERS - 1);  /* last, first, others */
        int outside = k < 2;
        float x0 = X(RING_X + sign[i][0]),     y0 = Y(RING_Y + sign[i][1]);
        float x1 = X(RING_X + sign[i + 1][0]), y1 = Y(RING_Y + sign[i + 1][1]);
        float dx = x1 - x0, dy = y1 - y0, len = dx * dx + dy * dy;

        for (int y = fminf(y0, y1) - thick - 1; y <= fmaxf(y0, y1) + thick + 1; y++)
            for (int x = fminf(x0, x1) - thick - 1; x <= fmaxf(x0, x1) + thick + 1; x++) {
                /* the nearest place on the line: 0 = start, 1 = end */
                float t = fminf(fmaxf(((x - x0) * dx + (y - y0) * dy) / len, 0), 1);
                float away = hypotf(x - x0 - t * dx, y - y0 - t * dy);
                float down = (y - Y(RING_Y)) / (72 * unit) + 0.5f;  /* 0 = top */
                uint32_t colour = outside ? mix(SHADE, WHITE, down * 1.3f)
                                          : mix(LIGHT, DARK, down * 0.75f);

                dot(sheet, x, y, colour, fminf(thick - away + 0.5f, 1));
            }
    }
}

/* The bar. part = how full (0 to 1), shine = where the light spot is.
 * part < 0: the empty bar. */
#define BAR_X -220
#define BAR_W 440
#define BAR_Y 572
static void draw_bar(uint32_t *sheet, float part, float shine)
{
    float x0 = X(BAR_X), len = BAR_W * unit, cy = Y(BAR_Y);
    float r = fmaxf(5 * unit, 2);                   /* half the height */
    float full = part < 0 ? len : fmaxf(len * part, 2 * r);

    for (int y = cy - r - 1; y <= cy + r + 1; y++)
        for (int x = x0 - 1; x <= x0 + full + 1; x++) {
            /* distance to the middle line: this makes the round ends */
            float dx = x - fminf(fmaxf(x, x0 + r), x0 + full - r);
            float a = fminf(r - hypotf(dx, y - cy) + 0.5f, 1);
            float place = (x - x0) / len, d = (place - shine) * 9;

            if (a <= 0)
                continue;
            if (part < 0)
                dot(sheet, x, y, WHITE, a * 0.16f);
            else
                dot(sheet, x, y, mix(mix(DARK, LIGHT, place), WHITE,
                                     0.55f / (1 + d * d * d * d)), a);
        }
}

/* Everything that moves only when there is a new message. */
static void draw_still(void)
{
    memcpy(still, back, (size_t)width * height * 4);
    draw_ring(still, -1);
    draw_sign(still);
    draw_text(still, bold, TITLE, 0, 384, 92, 14, WHITE);
    draw_line(still, name, 458, 46, LIGHT);
    draw_line(still, tagline, 509, 44, PALE);
    draw_bar(still, -1, 0);
    draw_text(still, normal, message, 0, 616, 32, 2, WHITE);
}

/* ---- the real screen ---- */

/* Copy a part of "frame" to the screen (the corners are in units). Most
 * screens use 4 bytes for each dot, but some use 3 or 2. */
static void show(float left, float top, float right, float bottom)
{
    int x0 = fmaxf(X(left), 0), x1 = fminf(X(right), width);
    int y0 = fmaxf(Y(top), 0),  y1 = fminf(Y(bottom), height);
    int bytes = v.bits_per_pixel / 8;

    for (int y = y0; y < y1; y++) {
        uint8_t *to = screen + (size_t)y * f.line_length + x0 * bytes;
        const uint32_t *from = frame + (size_t)y * width;

        for (int x = x0; x < x1; x++, to += bytes) {
            uint32_t c = from[x];
            uint32_t p = (c >> 16 & 255) >> (8 - v.red.length)   << v.red.offset
                       | (c >>  8 & 255) >> (8 - v.green.length) << v.green.offset
                       | (c       & 255) >> (8 - v.blue.length)  << v.blue.offset;

            if (bytes == 4)
                *(uint32_t *)to = p;
            else
                for (int i = 0; i < bytes; i++)
                    to[i] = p >> 8 * i;
        }
    }
}

static int open_screen(void)
{
    int fb = open("/dev/fb0", O_RDWR);
    size_t size;

    if (fb < 0 || ioctl(fb, FBIOGET_VSCREENINFO, &v) < 0
        || ioctl(fb, FBIOGET_FSCREENINFO, &f) < 0 || v.bits_per_pixel < 15)
        return 0;
    /* "Show my screen now." Without this, a screen driver such as QEMU's
     * keeps GRUB's picture until the first text is printed. */
    v.activate = FB_ACTIVATE_NOW | FB_ACTIVATE_FORCE;
    ioctl(fb, FBIOPUT_VSCREENINFO, &v);
    width  = v.xres;
    height = v.yres;
    unit = fminf(width / SHEET_W, height / SHEET_H);
    size = (size_t)width * height * 4;
    back  = malloc(size);
    still = malloc(size);
    frame = malloc(size);
    screen = mmap(NULL, f.smem_len, PROT_READ | PROT_WRITE, MAP_SHARED, fb, 0);
    return back && still && frame && screen != MAP_FAILED;
}

static const void *open_file(const char *name, size_t size)
{
    int fd = open(name, O_RDONLY);
    void *data = mmap(NULL, size, PROT_READ, MAP_PRIVATE, fd, 0);

    /* a file that is too short would crash us later */
    if (fd < 0 || data == MAP_FAILED || lseek(fd, 0, SEEK_END) < (off_t)size)
        return NULL;
    return data;
}

/* Which background has nearly the same shape as this screen? */
static const uint32_t *open_background(void)
{
    char path[64];
    int best = 0;
    float shape = logf((float)width / height), nearest = 100;

    for (int i = 0; i < BACKS; i++) {
        float away = fabsf(logf((float)backs[i][0] / backs[i][1]) - shape);

        if (away < nearest) {
            nearest = away;
            best = i;
        }
    }
    BACK_W = backs[best][0];
    BACK_H = backs[best][1];
    snprintf(path, sizeof path, "/etc/splash/background-%dx%d.raw", BACK_W, BACK_H);
    return open_file(path, (size_t)BACK_W * BACK_H * 4);
}

/* ---- the messages ---- */

/* 1 = there is a new message, 0 = nothing new, -1 = /init is finished */
static int read_message(void)
{
    struct pollfd input = { .fd = 0, .events = POLLIN };
    char line[100], *text;
    size_t n = 0;

    if (poll(&input, 1, 0) <= 0)
        return 0;
    while (n < sizeof line - 1 && read(0, &line[n], 1) == 1 && line[n] != '\n')
        n++;
    if (n == 0)
        return -1;
    line[n] = 0;
    target = strtol(line, &text, 10);
    snprintf(message, sizeof message, "%s", text + (*text == ' '));
    return 1;
}

static float seconds(void)
{
    static time_t start;
    struct timespec t;

    clock_gettime(CLOCK_MONOTONIC, &t);
    if (!start)
        start = t.tv_sec;
    return t.tv_sec - start + t.tv_nsec / 1e9f;
}

/* No graphics screen? Then the messages come as simple text. */
static int text_only(int tty)
{
    int news;

    while ((news = read_message()) >= 0)
        if (news)
            dprintf(tty, "[%3.0f%%] %s\n", target, message);
        else
            usleep(20000);
    return 0;
}

int main(int argc, char **argv)
{
    int off = argc > 1 && !strcmp(argv[1], "off");
    int tty = open("/dev/tty1", O_RDWR | O_NOCTTY);
    int finished = 0;
    float progress = 0, next = 0, start, last;

    bold    = open_file("/etc/splash/bold.raw",   sizeof *bold);
    normal  = open_file("/etc/splash/normal.raw", sizeof *normal);
    name    = open_file("/etc/splash/name.raw",    LINE_W * LINE_H);
    tagline = open_file("/etc/splash/tagline.raw", LINE_W * LINE_H);
    if (!bold || !normal || !name || !tagline || !open_screen()
        || !(picture = open_background()))   /* needs the screen size */
        return text_only(tty);

    ioctl(tty, KDSETMODE, KD_GRAPHICS);     /* no text and no cursor now */
    draw_background();
    draw_still();
    memcpy(frame, back, (size_t)width * height * 4);
    show(-1e6, -1e6, 1e6, 1e6);             /* the whole screen */

    for (start = last = seconds(); ; ) {
        float now = seconds(), age = now - start;

        /* Our system starts in less than a second. So each message stays
         * for at least half a second, or nobody could read it. */
        if (now >= next) {
            int news = read_message();

            if (news > 0) {
                draw_still();
                next = now + 0.5f;
            } else if (news < 0) {
                if (finished)
                    break;
                finished = 1;
                target = 100;
                next = now + 0.6f;
            }
        }

        /* go smoothly to the target, not in one jump */
        progress += (target - progress) * fminf((now - last) * 8, 1);
        last = now;

        /* the first half second: everything appears slowly */
        int visible = fminf(age * 2, 1) * 256;

        for (int y = fmaxf(Y(120), 0); y < fminf(Y(650), height); y++)
            for (int i = y * width; i < (y + 1) * width; i++)
                frame[i] = visible < 256 ? mix256(back[i], still[i], visible) : still[i];
        if (age > 0.25f) {
            char number[8];

            draw_ring(frame, age * 4);
            draw_bar(frame, progress / 100, fmodf(age * 0.8f, 1.6f) - 0.3f);
            snprintf(number, sizeof number, "%.0f%%", progress);
            draw_text(frame, normal, number, 262, BAR_Y, 28, 2, PALE);
        }
        show(-SHEET_W / 2, 120, SHEET_W / 2, 650);
        usleep(25000);
    }

    if (!off)
        ioctl(tty, KDSETMODE, KD_TEXT);     /* give the screen back */
    return 0;
}
