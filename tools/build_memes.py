#!/usr/bin/env python3
"""Rebuild memes/index.html from whatever is in the memes/ folder.

Drop files into memes/:
  pictures  .jpg .jpeg .png .webp .avif
  gifs      .gif
  videos    .mp4 .webm .mov .m4v
and put links (YouTube, Vimeo, anything) one per line in memes/links.txt.
Lines starting with # in links.txt are ignored.

Then run:   python3 tools/build_memes.py
To link to one YouTube meme, use its video id: memes/#crv99-LT4j8
Newest first, by when each file (or links.txt line) was first committed.
Only the part of memes/index.html between the MEMES markers gets rewritten.
"""
import html, os, re, subprocess, sys, time
from urllib.parse import quote, urlparse, parse_qs

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FOLDER = os.path.join(ROOT, "memes")
PAGE = os.path.join(FOLDER, "index.html")
LINKS = os.path.join(FOLDER, "links.txt")
START, END = "<!-- MEMES:START (made by tools/build_memes.py, edits here get overwritten) -->", "<!-- MEMES:END -->"

PICS = {".jpg", ".jpeg", ".png", ".webp", ".avif", ".gif"}
VIDS = {".mp4", ".webm", ".mov", ".m4v"}
NOW = int(time.time())


def git(*args):
    try:
        return subprocess.run(["git", *args], cwd=ROOT, capture_output=True, text=True, check=True).stdout
    except Exception:
        return ""


def added_at(path):
    """Unix time the file was first committed; files not committed yet count as now."""
    out = git("log", "--diff-filter=A", "--follow", "--format=%at", "--", os.path.relpath(path, ROOT)).split()
    return int(out[-1]) if out else NOW


def link_times():
    """Unix time each line of links.txt was written (git blame); uncommitted lines count as now."""
    times = {}
    out = git("blame", "--line-porcelain", "--", os.path.relpath(LINKS, ROOT))
    line_no, t = None, NOW
    for row in out.splitlines():
        m = re.match(r"^[0-9a-f]{40} \d+ (\d+)", row)
        if m:
            line_no = int(m.group(1)); t = NOW
        elif row.startswith("author-time "):
            t = int(row.split()[1])
        elif row.startswith("committer ") and "Not Committed Yet" in row:
            t = NOW
        elif row.startswith("\t") and line_no is not None:
            times[line_no] = t
    return times


def youtube_id(u):
    p = urlparse(u)
    host = p.netloc.lower().removeprefix("www.").removeprefix("m.")
    if host == "youtu.be":
        return p.path.strip("/").split("/")[0]
    if host.endswith("youtube.com"):
        if p.path == "/watch":
            return parse_qs(p.query).get("v", [None])[0]
        m = re.match(r"^/(shorts|embed|live)/([^/?#]+)", p.path)
        if m:
            return m.group(2)
    return None


def vimeo_id(u):
    m = re.match(r"^https?://(www\.)?vimeo\.com/(\d+)", u)
    return m.group(2) if m else None


def card_for_url(u):
    e = html.escape(u, quote=True)
    ext = os.path.splitext(urlparse(u).path)[1].lower()
    yt = youtube_id(u)
    if yt:
        return f'<div class="m embed" id="{html.escape(yt)}"><iframe src="https://www.youtube-nocookie.com/embed/{html.escape(yt)}" loading="lazy" allowfullscreen allow="encrypted-media; picture-in-picture"></iframe></div>'
    vm = vimeo_id(u)
    if vm:
        return f'<div class="m embed"><iframe src="https://player.vimeo.com/video/{vm}" loading="lazy" allowfullscreen></iframe></div>'
    if ext in VIDS:
        return f'<div class="m"><video src="{e}" controls playsinline preload="metadata"></video></div>'
    if ext in PICS:
        return f'<div class="m"><a href="{e}"><img src="{e}" loading="lazy" alt=""></a></div>'
    host = html.escape(urlparse(u).netloc.removeprefix("www.") or u)
    return f'<div class="m link"><a href="{e}" target="_blank" rel="noopener">↗ {host}</a></div>'


def card_for_file(name):
    src = html.escape(quote(name), quote=True)
    ext = os.path.splitext(name)[1].lower()
    if ext in VIDS:
        return f'<div class="m"><video src="{src}" controls playsinline preload="metadata"></video></div>'
    return f'<div class="m"><a href="{src}"><img src="{src}" loading="lazy" alt=""></a></div>'


def main():
    items = []
    for name in sorted(os.listdir(FOLDER)):
        ext = os.path.splitext(name)[1].lower()
        if ext in PICS or ext in VIDS:
            items.append((added_at(os.path.join(FOLDER, name)), name, card_for_file(name)))
    if os.path.exists(LINKS):
        times = link_times()
        with open(LINKS, encoding="utf-8") as f:
            for i, line in enumerate(f, start=1):
                u = line.strip()
                if u and not u.startswith("#"):
                    items.append((times.get(i, NOW), f"~{i:06d}", card_for_url(u)))
    items.sort(key=lambda t: (-t[0], t[1]))

    body = "\n".join("  " + c for _, _, c in items)
    page = open(PAGE, encoding="utf-8").read()
    if START not in page or END not in page:
        sys.exit("memes/index.html is missing the MEMES markers")
    before, rest = page.split(START, 1)
    _, after = rest.split(END, 1)
    middle = f"\n{body}\n" if body else "\n"
    open(PAGE, "w", encoding="utf-8").write(f"{before}{START}{middle}{END}{after}")
    print(f"memes/index.html: {len(items)} memes")


if __name__ == "__main__":
    main()
