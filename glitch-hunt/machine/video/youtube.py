#!/usr/bin/env python3
"""youtube.py: all clips in one film, from youtube.json.      python3 youtube.py [clip ...]     only renders the named clips, joins nothing

"clips" is the order of the film; add, drop or move entries and run again. Only what changed is rendered (work/<key>.mp4 is kept).
  {"clip": name in web_cuts.json, "title": "...", "how": ["short line", ...], "status": "...", "chapter": "...", "section": "...", "parts": [...], "hold": s}
Only clip and title are needed. The cut comes from web_cuts.json unless the entry has its own "parts" or "hold". "chapter" is the line in the
description when it should differ from the title, "section" a small line above the number. {"card": "...", "text": "...", "seconds": 4, "chapter": "..."} between clips is a card of its own.
"reword" changes captions of web_cuts.json for this film. A held picture carries a "paused" mark: the first one
lasts "lead" seconds, later ones appear where a caption would go by too fast to read.
Output: $GH_YOUTUBE/mm-glitches.mp4 (1920x1080, 60 fps, h264, no sound; sound.py adds it), thumb.jpg, description.txt.
$GH_YOUTUBE_JSON names another film's settings in place of youtube.json; give that film its own $GH_YOUTUBE."""
import concurrent.futures, hashlib, json, math, os, subprocess, sys, tempfile

from PIL import Image, ImageDraw, ImageFont

import web
from pad import H as SH, font as strong

HERE = web.HERE
OUT = os.environ.get("GH_YOUTUBE", "/home/user/ext/glitch-hunt-emu/youtube")
WORK, JOBS, FPS = OUT + "/work", 2, 60
BG, INK, WHITE, DIM, LINE, YELLOW, DARK = "#141414", "#cccccc", "#ffffff", "#9a9a9a", "#3a3a3a", "#f2d544", "#141200"
HEAD = ("/usr/share/fonts/X11/Type1/c0583bt_.pfb", "/usr/share/fonts/truetype/liberation/LiberationMono-Bold.ttf")
BODY = ("/usr/share/fonts/opentype/inter/Inter-Regular.otf", "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf")
PANEL, L, R = 672, 48, 624
SPANS = {}                                                            # rendered file -> (part, seconds paused before, seconds held after), for sound.py
VERSION = 6                                                           # raise it when the look changes


def face(files, size):
    for f in files:
        if os.path.exists(f): return ImageFont.truetype(f, size)
    return strong(size)


def wrap(d, text, f, room):
    lines, line = [], ""
    for w in text.split():
        t = (line + " " + w).strip()
        if d.textlength(t, font=f) <= room or not line: line = t
        else: lines.append(line); line = w
    return lines + [line]


def write(d, x, y, text, f, fill, room, step):
    """Wrapped text; gives back the y below it."""
    for line in wrap(d, text, f, room): d.text((x, y), line, font=f, fill=fill); y += step
    return y


def panel(short, title, how=(), status="", number=None, section=""):
    im = Image.new("RGB", (1920, 1080), BG); d = ImageDraw.Draw(im); y = 48
    d.line([PANEL - 1, 0, PANEL - 1, 1080], fill=LINE, width=2)
    d.text((L, y), section or "Majora's Mask, N64 (US)", font=face(HEAD, 24), fill=DIM); y += 40
    d.rectangle([L, y, R, y + 3], fill="#e8e8e8"); y += 30
    if number is not None:
        f = face(HEAD, 60); w = d.textlength(str(number), font=f)
        d.rectangle([L, y, L + w + 28, y + 68], fill=YELLOW); d.text((L + 14, y + 34), str(number), font=f, fill=DARK, anchor="lm"); y += 92
    for size in (46, 42, 38, 34):
        f = face(HEAD, size)
        if len(wrap(d, title, f, R - L)) <= 4 and max(d.textlength(x, font=f) for x in wrap(d, title, f, R - L)) <= R - L: break
    y = write(d, L, y, title, f, WHITE, R - L, round(size * 1.16)) + 22
    bottom = 1080 - 48
    f = face(BODY, 23); foot = wrap(d, short, f, R - L); top = bottom - 32 * len(foot)
    d.line([L, top - 18, R, top - 18], fill=LINE, width=2)
    for i, x in enumerate(foot): d.text((L, top + 32 * i), x, font=f, fill=DIM)
    if how:
        d.line([L, y, R, y], fill=LINE, width=2); y += 26
        room = top - 18 - y - (90 if status else 20)
        for size in (31, 29, 27, 25, 23):
            f = face(BODY, size); step, gap = round(size * 1.36), round(size * .62)
            if sum(len(wrap(d, x, f, R - L - 30)) * step + gap for x in how) <= room: break
        else: raise SystemExit(f"too much text beside the picture: {title}")
        for x in how:
            d.rectangle([L, y + size * .62 - 4, L + 9, y + size * .62 + 5], fill=INK)
            y = write(d, L + 30, y, x, f, INK, R - L - 30, step) + gap
    if status:
        y += 8; f = face(HEAD, 25); lines = wrap(d, status, f, R - L - 32); d.rectangle([L, y, L + max(d.textlength(x, font=f) for x in lines) + 32, y + 32 * len(lines) + 16], outline=DIM, width=2)
        write(d, L + 16, y + 9, status, f, WHITE, R - L - 32, 32)
    return im


def disclosure(c):
    im = Image.new("RGB", (1920, 1080), BG); d = ImageDraw.Draw(im); x, room = 240, 1440
    f = face(HEAD, 76); w = d.textlength(c["head"], font=f); d.rectangle([x, 150, x + w + 40, 250], fill=YELLOW); d.text((x + 20, 200), c["head"], font=f, fill=DARK, anchor="lm")
    d.rectangle([x, 290, x + room, 293], fill="#e8e8e8"); y = 345; f = face(BODY, 46)
    for i, p in enumerate(c["text"]): y = write(d, x, y, p, f, WHITE if i == 1 else INK, room, 66) + 40
    return im


def card(c, short):
    im = Image.new("RGB", (1920, 1080), BG); d = ImageDraw.Draw(im); f = face(HEAD, 76); w = d.textlength(c["card"], font=f)
    d.rectangle([240, 390, 280 + w, 490], fill=YELLOW); d.text((260, 440), c["card"], font=f, fill=DARK, anchor="lm"); write(d, 240, 530, c["text"], face(HEAD, 48), WHITE, 1440, 62)
    write(d, 240, 1000, short, face(BODY, 26), DIM, 1440, 36); return im


def end(c, short):
    im = Image.new("RGB", (1920, 1080), BG); d = ImageDraw.Draw(im); y = 150
    d.rectangle([96, y, 1824, y + 3], fill="#e8e8e8"); y += 48
    d.text((96, y), c["head"], font=face(HEAD, 56), fill=WHITE); y += 96
    f = face(HEAD, 56); w = d.textlength(c["link"], font=f); d.rectangle([96, y, 96 + w + 36, y + 84], fill=YELLOW); d.text((114, y + 42), c["link"], font=f, fill=DARK, anchor="lm"); y += 150
    write(d, 96, y, short, face(BODY, 32), INK, 760, 46)                # the lower right stays free for the end screen
    return im


X264 = ["-an", "-r", str(FPS), "-c:v", "libx264", "-preset", "medium", "-profile:v", "high", "-crf", "17", "-pix_fmt", "yuv420p", "-threads", "2", "-g", "120",
        "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709", "-color_range", "tv", "-video_track_timescale", "15360", "-movflags", "+faststart"]
TO_YUV = "scale=in_range=pc:out_color_matrix=bt709:out_range=tv,format=yuv420p"


def ff(*args): subprocess.run(["nice", "-n", "10", "ffmpeg", "-v", "error", "-y", *map(str, args)], check=True)


def seconds(path): return float(subprocess.run(["ffprobe", "-v", "error", "-show_entries", "format=duration", "-of", "csv=p=0", path], capture_output=True, text=True, check=True).stdout)


def keep(what, make):
    """Render once per content: make(path) runs only when nothing with this key is there."""
    out = f"{WORK}/{hashlib.sha1(json.dumps([VERSION, what]).encode()).hexdigest()[:16]}.mp4"
    if not os.path.exists(out): make(out + ".part.mp4"); os.replace(out + ".part.mp4", out)
    return out


def still(im, secs):
    def make(out):
        with tempfile.TemporaryDirectory() as t: im.save(t + "/a.png"); ff("-loop", 1, "-framerate", FPS, "-t", secs, "-i", t + "/a.png", "-vf", TO_YUV, *X264, out)
    return [keep([hashlib.sha1(im.tobytes()).hexdigest(), secs], make)]


def holds(parts, lead, reading):
    """Seconds to hold each part's first picture: "lead" at the start, and where a caption needs longer to read than it is up."""
    out, i = [0] * len(parts), 0
    while i < len(parts):
        j = i
        while j + 1 < len(parts) and parts[j + 1][3] == parts[i][3]: j += 1
        up = sum((p[1] - p[0]) / p[2] for p in parts[i:j + 1]); short = .8 + reading * len(parts[i][3].split()) - up
        out[i] = round(max(lead if i == 0 else 0, min(max(short, 1), 3) if short > .6 else 0), 2); i = j + 1
    return out


def segment(im, parts, hold, lead=3.0, reading=.3):
    """The film parts at the right of the panel, one file for each part."""
    parts = [(list(p) + [None] * 3)[:7] for p in parts]; waits = holds(parts, lead, reading); side = im.crop((0, 0, PANEL, 1080)); mark = hashlib.sha1(side.tobytes()).hexdigest()
    return [piece(side, mark, p, w, hold if i == len(parts) - 1 else 0) for i, (p, w) in enumerate(zip(parts, waits))]


def piece(side, mark, part, wait, hold):
    a, b, speed, caption, film, zoom, says = part; film = f"{web.RUNS}/{film}.mp4"
    def make(out):
        with tempfile.TemporaryDirectory() as t:
            side.save(t + "/side.png"); web.layer(caption, says or speed, t + "/run.png"); web.layer(caption, 1, t + "/wait.png")
            im = Image.open(t + "/wait.png"); web.mark(im, "paused", "||"); im.save(t + "/wait.png")
            near = f",split[p][q];[q]crop={zoom[2]}:{zoom[2] * 3 // 4}:{zoom[0]}:{zoom[1]},scale={web.W}:{web.H}:flags=neighbor[z];[p][z]overlay=0:0" if zoom else ""
            pads = f",tpad=start_mode=clone:start_duration={wait}:stop_mode=clone:stop_duration={hold}" if wait or hold else ""
            png = f"scale=in_range=pc:out_color_matrix=bt709:out_range=tv,format=yuva420p"
            graph = (f"[0:v]setpts=(PTS-STARTPTS)/{speed},fps={FPS},scale=in_color_matrix=bt601:in_range=tv:out_color_matrix=bt709:out_range=tv{near}{pads},setsar=1[v];[1:v]{png}[run];[2:v]{png}[wait];[3:v]{png}[side];"
                     f"[v][run]overlay=0:0:enable='gte(t,{wait})'[x];[x][wait]overlay=0:0:enable='lt(t,{wait})',pad=1920:1080:{PANEL}:0[y];[y][side]overlay=0:0,format=yuv420p[out]")
            ff("-ss", a, "-t", round(b - a, 3), "-i", film, "-i", t + "/run.png", "-i", t + "/wait.png", "-i", t + "/side.png", "-filter_complex", graph, "-map", "[out]", *X264, out)
    out = keep([mark, part, wait, hold, os.path.getsize(film), int(os.path.getmtime(film))], make); SPANS[out] = (part, wait, hold); return out


def thumb(c, short):
    """The picture for YouTube, 1280x720."""
    with tempfile.TemporaryDirectory() as t:
        ff("-ss", c["at"], "-i", f"{web.RUNS}/{c['film']}.mp4", "-frames:v", 1, "-vf", f"crop={web.W}:{web.H}:0:0", t + "/a.png"); pic = Image.open(t + "/a.png").convert("RGB")
    im = Image.new("RGB", (1280, 720), BG); w = 960; im.paste(pic.resize((w, 720), Image.LANCZOS), (1280 - w, 0)); d = ImageDraw.Draw(im)
    shade = Image.new("L", (1280, 1)); shade.putdata([255 if x < 490 else max(0, 255 - 3 * (x - 490)) for x in range(1280)]); im.paste(Image.new("RGB", (1280, 720), BG), (0, 0), shade.resize((1280, 720))); y = 60
    for i, line in enumerate(c["lines"]):
        f = face(HEAD, 84 if i < 2 else 58); w = d.textlength(line, font=f)
        if i == c.get("marked", 0): d.rectangle([40, y - 4, 40 + w + 32, y + 92], fill=YELLOW)
        d.text((56, y + 44), line, font=f, fill=DARK if i == c.get("marked", 0) else WHITE, anchor="lm"); y += 112 if i < 2 else 76
    write(d, 56, 640, c["small"], face(BODY, 27), WHITE, 560, 36); im.save(f"{OUT}/thumb.jpg", quality=92)


def clock(s): s = math.ceil(s - .01); return f"{s // 60}:{s % 60:02d}"


def plan(only=()):
    """Render what is missing. Gives back the settings, [(files, seconds)] in the order of the film, and a function that fills in the number of clips."""
    Y = json.load(open(os.environ.get("GH_YOUTUBE_JSON", HERE + "/youtube.json"))); cuts = json.load(open(HERE + "/web_cuts.json")); short = Y["short"]; os.makedirs(WORK, exist_ok=True)
    def clip(n, c):
        w = cuts.get(c["clip"], {}); parts = [(list(p) + [None] * 4)[:7] for p in c.get("parts") or w["parts"]]
        for q, p in zip([[None] * 3 + [w.get("caption", c["title"])]] + parts, parts): p[3] = p[3] or q[3]; p[3] = Y.get("reword", {}).get(p[3], p[3]); p[4] = p[4] or w.get("clip", c["clip"])
        return segment(panel(short, c["title"], c.get("how", ()), c.get("status", ""), n, c.get("section", "")), parts, max(c.get("hold", w.get("hold", 0)), 1.0), c.get("lead", Y["lead"]), Y["reading"])
    o = Y["open"]
    jobs = [("open", lambda: segment(panel(short, count(o["title"]), o.get("how", ())), o["parts"], 0, 0, 0)), ("disclosure", lambda: still(disclosure(Y["disclosure"]), Y["disclosure"]["seconds"]))]
    n = 0
    for c in Y["clips"]:
        if "card" in c: jobs.append((c["card"], lambda c=c: still(card(c, short), c["seconds"]))); continue
        n += 1; jobs.append((c["clip"], lambda n=n, c=c: clip(n, c)))
    count = lambda text: text.replace("{n}", str(n))
    jobs += [("end", lambda: still(end(Y["end"], short), Y["end"]["seconds"]))]
    def run(job):
        files = job[1](); s = sum(map(seconds, files)); print(f"{job[0]:36s}{s:7.2f} s {sum(map(os.path.getsize, files)) / 1e6:6.1f} MB  {' '.join(os.path.basename(f)[:-4] for f in files)}", flush=True); return files, s
    with concurrent.futures.ThreadPoolExecutor(JOBS) as pool: done = list(pool.map(run, [j for j in jobs if not only or j[0] in only]))
    return Y, done, count


def main():
    only = sys.argv[1:]; Y, done, count = plan(only); short = Y["short"]
    if only: return
    with open(WORK + "/list.txt", "w") as f: f.writelines(f"file '{p}'\n" for files, _ in done for p in files)
    ff("-f", "concat", "-safe", 0, "-i", WORK + "/list.txt", "-c", "copy", "-movflags", "+faststart", f"{OUT}/new.mp4"); os.replace(f"{OUT}/new.mp4", f"{OUT}/mm-glitches.mp4")
    names = [Y["disclosure"]["chapter"], None] + [c.get("chapter") or c.get("title") for c in Y["clips"]] + [Y["end"]["chapter"]]
    at, chapters = 0.0, []
    for name, (_, s) in zip(names, done):
        if name and chapters and at - chapters[-1][0] < 10: chapters[-1][1] += ": " + name      # YouTube wants 10 s between chapters
        elif name: chapters.append([at, name])
        at += s
    title = count(Y["title"]); assert len(title) < 100, title
    text = count("\n".join(Y["description"])).replace("{disclosure}", Y["disclosure"]["head"] + "\n" + "\n".join(Y["disclosure"]["text"]))
    open(OUT + "/description.txt", "w").write(title + "\n\n" + text.replace("{chapters}", "\n".join(f"{clock(t)} {n}" for t, n in chapters)) + "\n")
    thumb({**Y["thumb"], "lines": [count(x) for x in Y["thumb"]["lines"]]}, short); print(f"{OUT}/mm-glitches.mp4  {clock(at)}  {os.path.getsize(OUT + '/mm-glitches.mp4') / 1e6:.0f} MB")


if __name__ == "__main__": main()
