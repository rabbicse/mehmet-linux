#!/usr/bin/env python3
"""Draw the GRUB splash picture: iso/theme/splash.png (1024x768).

GRUB shows this picture behind its boot menu, the way Ubuntu or Windows
show a logo while booting. The big letters use the SAME 5x5 pixel font as
the boot banner in applications/init/init.c, just with bigger pixels.

Run:  python3 scripts/make-splash.py     (needs python3-pil)
The PNG is committed to git, so building the OS does not need Python.
"""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

W, H = 1024, 768
OUT = Path(__file__).resolve().parent.parent / "iso" / "theme" / "splash.png"

# Same letters as font[] in init.c: '#' = pixel on
FONT = {
    "M": ["#   #", "## ##", "# # #", "#   #", "#   #"],
    "E": ["#####", "#    ", "#### ", "#    ", "#####"],
    "H": ["#   #", "#   #", "#####", "#   #", "#   #"],
    "T": ["#####", "  #  ", "  #  ", "  #  ", "  #  "],
    "L": ["#    ", "#    ", "#    ", "#    ", "#####"],
    "I": ["###", " # ", " # ", " # ", "###"],
    "N": ["#   #", "##  #", "# # #", "#  ##", "#   #"],
    "U": ["#   #", "#   #", "#   #", "#   #", " ### "],
    "X": ["#   #", " # # ", "  #  ", " # # ", "#   #"],
}
WORDS = [("MEHMET", (0, 200, 230)), ("LINUX", (250, 200, 40))]
PX = 12            # size of one font pixel on screen
LETTER_GAP = 1     # empty font-pixels between letters
WORD_GAP = 3       # empty font-pixels between words

img = Image.new("RGB", (W, H))
d = ImageDraw.Draw(img)

# background: vertical gradient, dark navy -> near black
for y in range(H):
    t = y / H
    d.line([(0, y), (W, y)], fill=(int(10 + 10 * (1 - t)), int(18 + 22 * (1 - t)), int(40 + 40 * (1 - t))))

# width of the banner in font pixels, to centre it
cols = sum(sum(len(FONT[c][0]) + LETTER_GAP for c in w) for w, _ in WORDS)
cols += WORD_GAP * (len(WORDS) - 1) - LETTER_GAP
x = (W - cols * PX) // 2
top = 70

for word, color in WORDS:
    shadow = tuple(c // 4 for c in color)
    for ch in word:
        glyph = FONT[ch]
        for r, row in enumerate(glyph):
            for c, bit in enumerate(row):
                if bit == "#":
                    x0, y0 = x + c * PX, top + r * PX
                    d.rectangle([x0 + 3, y0 + 3, x0 + PX + 2, y0 + PX + 2], fill=shadow)
                    d.rectangle([x0, y0, x0 + PX - 2, y0 + PX - 2], fill=color)
        x += (len(glyph[0]) + LETTER_GAP) * PX
    x += (WORD_GAP - LETTER_GAP) * PX


def text(y, s, size, color):
    try:
        f = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", size)
    except OSError:
        f = ImageFont.load_default()
    w = d.textlength(s, font=f)
    d.text(((W - w) / 2, y), s, font=f, fill=color)


text(150, "Learning Edition 0.1  -  from CPU reset to a Linux system", 22, (170, 190, 210))
d.line([(W // 2 - 300, 190), (W // 2 + 300, 190)], fill=(0, 120, 150), width=2)

OUT.parent.mkdir(parents=True, exist_ok=True)
img.save(OUT)   # 8-bit RGB, not interlaced: the PNG type GRUB can read
print(f"OK: splash -> {OUT}")
