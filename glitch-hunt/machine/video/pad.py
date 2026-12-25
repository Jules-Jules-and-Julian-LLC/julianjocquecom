"""The strip below the picture: caption on the left, controller on the right."""
from PIL import Image, ImageDraw, ImageFont

H = 144
FONTS = ("/usr/share/fonts/opentype/inter/Inter-SemiBold.otf", "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
         "/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf")
BG, OFF, EDGE, INK = (16, 16, 20), (44, 44, 52), (84, 84, 96), (235, 235, 240)
BLUE, GREEN, YELLOW, GREY, RED = (70, 130, 255), (40, 190, 90), (250, 200, 40), (225, 225, 235), (235, 70, 60)
S = 3                                                                 # drawn larger, then scaled down: smooth edges


def font(size):
    for f in FONTS:
        try: return ImageFont.truetype(f, size)
        except OSError: pass
    return ImageFont.load_default(size)


class Strip:
    def __init__(self, width, caption="", pad=True):
        self.w, self.pad, self.cache = width, pad, {}
        self.base = Image.new("RGB", (width, H), BG)
        if caption: self._caption(caption, width - (560 if pad else 48))

    def _caption(self, text, room):
        d = ImageDraw.Draw(self.base)
        for size in range(38, 17, -2):
            f, lines, line = font(size), [], ""
            for word in text.split():
                t = (line + " " + word).strip()
                if d.textlength(t, font=f) <= room or not line: line = t
                else: lines.append(line); line = word
            lines.append(line); step = round(size * 1.3)
            if step * len(lines) <= H - 20 and max(d.textlength(x, font=f) for x in lines) <= room and (len(lines) < 2 or size <= 32): break
        y = (H - step * len(lines)) // 2
        for x in lines: d.text((28, y), x, font=f, fill=INK); y += step

    def draw(self, held, recent, x, y):
        """held, recent: frozensets of button names; recent ones were let go a moment ago and still show a ring."""
        key = (held, recent - held, x, y)
        if key not in self.cache:
            if len(self.cache) > 50: self.cache.clear()
            im = self.base.copy()
            if self.pad: im.paste(self._pad(*key), (self.w - 520, 0))
            self.cache[key] = im
        return self.cache[key]

    def _pad(self, held, recent, x, y):
        im = Image.new("RGB", (520 * S, H * S), BG); d = ImageDraw.Draw(im); small, big = font(19 * S), font(25 * S)

        def look(b, colour):
            if b in held: return dict(fill=colour, outline=(255, 255, 255), width=3 * S), (10, 10, 14)
            if b in recent: return dict(fill=OFF, outline=colour, width=4 * S), colour
            return dict(fill=OFF, outline=EDGE, width=2 * S), (150, 150, 162)

        def circle(b, cx, cy, r, colour, label, f):
            st, ink = look(b, colour); d.ellipse([(cx - r) * S, (cy - r) * S, (cx + r) * S, (cy + r) * S], **st)
            if label in "<>v^": self._arrow(d, cx, cy, r * .5, label, ink)
            else: d.text((cx * S, cy * S), label, font=f, fill=ink, anchor="mm")

        def bar(b, x0, y0, x1, y1, label, colour=GREY):
            st, ink = look(b, colour); d.rounded_rectangle([x0 * S, y0 * S, x1 * S, y1 * S], 9 * S, **st)
            d.text(((x0 + x1) / 2 * S, (y0 + y1) / 2 * S), label, font=small, fill=ink, anchor="mm")

        # stick: the ring is the full way out (about 80 in the game's units)
        cx, cy, r = 74, 72, 52
        d.ellipse([(cx - r) * S, (cy - r) * S, (cx + r) * S, (cy + r) * S], fill=OFF, outline=EDGE, width=2 * S)
        m = max(1.0, (x * x + y * y) ** .5 / 85); px, py = cx + x / m / 85 * (r - 14), cy - y / m / 85 * (r - 14); moved = x or y
        if moved: d.line([cx * S, cy * S, px * S, py * S], fill=RED, width=6 * S)
        d.ellipse([(px - 15) * S, (py - 15) * S, (px + 15) * S, (py + 15) * S], fill=RED if moved else (130, 130, 142), outline=(255, 255, 255) if moved else EDGE, width=2 * S)
        # shoulder buttons, start
        bar("L", 146, 16, 196, 48, "L"); bar("Z", 204, 16, 254, 48, "Z"); bar("R", 262, 16, 312, 48, "R")
        # directional pad only lights up when used
        for b, dx, dy, a in (("DU", 0, -1, "^"), ("DD", 0, 1, "v"), ("DL", -1, 0, "<"), ("DR", 1, 0, ">")):
            st, ink = look(b, GREY); qx, qy = 174 + dx * 22, 95 + dy * 22
            d.rectangle([(qx - 11) * S, (qy - 11) * S, (qx + 11) * S, (qy + 11) * S], **st); self._arrow(d, qx, qy, 5, a, ink)
        bar("START", 220, 79, 304, 111, "START", RED)
        circle("B", 344, 52, 24, GREEN, "B", big); circle("A", 376, 100, 26, BLUE, "A", big)
        for b, qx, qy, a in (("CU", 456, 30, "^"), ("CL", 422, 64, "<"), ("CR", 490, 64, ">"), ("CD", 456, 98, "v")): circle(b, qx, qy, 20, YELLOW, a, small)
        return im.resize((520, H), Image.LANCZOS)

    @staticmethod
    def _arrow(d, cx, cy, r, a, ink):
        p = {"^": ((-r, r * .7), (r, r * .7), (0, -r)), "v": ((-r, -r * .7), (r, -r * .7), (0, r)),
             "<": ((r * .7, -r), (r * .7, r), (-r, 0)), ">": ((-r * .7, -r), (-r * .7, r), (r, 0))}[a]
        d.polygon([((cx + u) * S, (cy + v) * S) for u, v in p], fill=ink)
