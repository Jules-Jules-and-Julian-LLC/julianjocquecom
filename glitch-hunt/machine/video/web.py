#!/usr/bin/env python3
"""web.py [name ...]: cut the films into short clips for the page, as written down in web_cuts.json.

{"name": {"poster": seconds, "caption": "...", "parts": [[from, to, speed, "caption for this part"], ...], "clip": "other film"}}
Times are seconds in the film runs/<clip>.mp4. speed 1 is real time; anything faster gets a mark like x8 in the picture, anything slower the word slow. A part may
name another film as a fifth entry, and [left, top, width] of the picture to blow up as a sixth. A seventh is the
speed to print when the film itself is already a time lapse. "hold": seconds the last picture stays. Output: web/<name>.mp4 (832x720, 30 fps,
h264, no sound, under 3 MB) and web/<name>.jpg, the picture at "poster" seconds of the finished cut."""
import json, os, subprocess, sys, tempfile

from PIL import Image, ImageDraw

from pad import H as SH, Strip, font

HERE = os.path.dirname(os.path.abspath(__file__))
RUNS = os.environ.get("GH_RUNS", "/home/user/ext/glitch-hunt-emu/runs")
WEB = os.environ.get("GH_WEB", "/home/user/ext/glitch-hunt-emu/web")
W, H, LIMIT = 1248, 936, 2.95e6


def mark(im, text, kind):
    """The small mark on the right edge of the picture: kind ">>" for faster, "||" for a held picture, "" for none."""
    d = ImageDraw.Draw(im); w, h = 152 + 24 * (len(text) > 4) + 14 * (kind == "||"), 68; x, y = W - 24 - w, 330
    d.rounded_rectangle([x, y, x + w, y + h], 16, fill=(16, 16, 20, 215), outline=(235, 235, 240, 255), width=3)
    for k in (0, 18) if kind else ():
        if kind == ">>": d.polygon([(x + 16 + k, y + 18), (x + 16 + k, y + h - 18), (x + 34 + k, y + h / 2)], fill=(250, 200, 40, 255))
        else: d.rectangle([x + 20 + k * .8, y + 20, x + 28 + k * .8, y + h - 20], fill=(250, 200, 40, 255))
    d.text((x + (w / 2 + 24 if kind else w / 2), y + h / 2), text, font=font(42 if kind != "||" else 32), fill=(235, 235, 240, 255), anchor="mm")


def layer(caption, speed, path):
    """What goes over the film: the caption's half of the strip, and the speed mark on the right edge of the picture."""
    im = Image.new("RGBA", (W, H + SH), (0, 0, 0, 0)); im.paste(Strip(W, caption).base.crop((0, 0, W - 520, SH)), (0, H))
    if speed != 1: mark(im, f"x{speed:g}" if speed > 1 else "slow", ">>" if speed > 1 else "")
    im.save(path)


def cut(name, c):
    with tempfile.TemporaryDirectory() as t:
        args, graph = [], []
        for i, p in enumerate(c["parts"]):
            a, b, speed, caption, film, zoom, mark = (list(p) + [None] * 5)[:7]
            layer(caption or c["caption"], mark or speed, f"{t}/{i}.png")
            args += ["-ss", str(a), "-t", str(b - a), "-i", f"{RUNS}/{film or c.get('clip', name)}.mp4", "-i", f"{t}/{i}.png"]
            hold = f",tpad=stop_mode=clone:stop_duration={c['hold']}" if c.get("hold") and i == len(c["parts"]) - 1 else ""
            near = f",split[a{i}][b{i}];[b{i}]crop={zoom[2]}:{zoom[2] * 3 // 4}:{zoom[0]}:{zoom[1]},scale={W}:{H}:flags=neighbor[z{i}];[a{i}][z{i}]overlay=0:0" if zoom else ""
            graph.append(f"[{2 * i}:v]setpts=(PTS-STARTPTS)/{speed},fps=30{near}[v{i}];[v{i}][{2 * i + 1}:v]overlay=0:0{hold},setsar=1[o{i}]")
        n = len(c["parts"])
        graph.append("".join(f"[o{i}]" for i in range(n)) + f"concat=n={n}:v=1:a=0,scale=832:720:flags=area,format=yuv420p[out]")
        out = f"{WEB}/{name}.mp4"; os.makedirs(WEB, exist_ok=True)
        x264 = lambda crf, preset, name: ["-an", "-r", "30", "-c:v", "libx264", "-preset", preset, "-crf", str(crf), "-threads", "2", "-movflags", "+faststart", f"{t}/{name}"]
        subprocess.run(["ffmpeg", "-v", "error", "-y", *args, "-filter_complex", ";".join(graph), "-map", "[out]", *x264(8, "ultrafast", "all.mp4")], check=True)
        for crf in (25, 27, 28, 30, 32, 34):
            subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", f"{t}/all.mp4", *x264(crf, "medium", "o.mp4")], check=True)
            if os.path.getsize(f"{t}/o.mp4") < LIMIT: break
        length = float(subprocess.run(["ffprobe", "-v", "error", "-show_entries", "format=duration", "-of", "csv=p=0", f"{t}/o.mp4"], capture_output=True, text=True).stdout)
        subprocess.run(["ffmpeg", "-v", "error", "-y", "-ss", str(min(c["poster"], length - 0.1)), "-i", f"{t}/o.mp4", "-frames:v", "1", "-q:v", "3", f"{WEB}/{name}.jpg"], check=True)
        subprocess.run(["cp", f"{t}/o.mp4", out], check=True)
    print(f"{name:36s}{length:6.1f} s {os.path.getsize(out) / 1e6:5.2f} MB crf {crf}  {c['caption']}", flush=True)


if __name__ == "__main__":
    cuts = json.load(open(os.path.join(HERE, "web_cuts.json")))
    for name in sys.argv[1:] or cuts: cut(name, cuts[name])
