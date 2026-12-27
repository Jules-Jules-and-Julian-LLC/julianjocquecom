#!/usr/bin/env python3
"""Rebuilds feed.xml (the blog's RSS feed) and sitemap.xml from the pages themselves.

    python3 tools/build_feed.py

Run it after adding a blog post or a new page, then push.

feed.xml     one entry per post on blog/index.html. A post is an <h2 id="..."> there.
             If the line after the h2 holds <time datetime="2026-12-27">, the entry gets that date.
             Entries carry the title and a link, not the text of the post.
sitemap.xml  every page a visitor can reach by clicking from the front page.
             Pages that only forward somewhere else are left out, and so are the two
             AI sections (ai_based, ai_orig), since the front page keeps their links hidden.
"""
import html, os, re, sys, urllib.parse
from email.utils import format_datetime
from datetime import datetime, timezone

SITE = 'https://julianjocque.com/'
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.chdir(ROOT)

def read(p):
    return open(p, encoding='utf-8', errors='replace').read()

def text(s):
    return html.unescape(re.sub(r'<[^>]+>', '', s)).strip()

def url(path):
    return SITE + urllib.parse.quote(path.replace(os.sep, '/'), safe="/(),-._~")

# ---------------------------------------------------------------- feed
home = read('index.html')
title = text(re.search(r'<title>(.*?)</title>', home, re.S).group(1))
desc = html.unescape(re.search(r'<meta name="description" content="(.*?)"', home).group(1))
blog = re.sub(r'<!--.*?-->', '', read('blog/index.html'), flags=re.S)
items = []
for m in re.finditer(r'<h2 id="([^"]+)">(.*?)</h2>(.{0,300})', blog, re.S):
    slug, name, after = m.group(1), ' '.join(text(m.group(2)).split()), m.group(3)
    when = re.match(r'\s*(?:<[^>]+>\s*)*<time datetime="(\d{4}-\d{2}-\d{2})"', after)
    items.append((slug, name, when.group(1) if when else None))
out = ['<?xml version="1.0" encoding="UTF-8"?>',
       '<rss version="2.0" xmlns:atom="http://www.w3.org/2005/Atom">', '<channel>',
       '  <title>%s</title>' % html.escape(title),
       '  <link>%s</link>' % SITE,
       '  <description>%s</description>' % html.escape(desc),
       '  <language>en</language>',
       '  <atom:link href="%sfeed.xml" rel="self" type="application/rss+xml"/>' % SITE]
for slug, name, when in items:
    link = SITE + 'blog/#' + slug
    out += ['  <item>', '    <title>%s</title>' % html.escape(name), '    <link>%s</link>' % link,
            '    <guid isPermaLink="true">%s</guid>' % link]
    if when:
        d = datetime.strptime(when, '%Y-%m-%d').replace(hour=12, tzinfo=timezone.utc)
        out.append('    <pubDate>%s</pubDate>' % format_datetime(d))
    out.append('  </item>')
out += ['</channel>', '</rss>', '']
open('feed.xml', 'w', encoding='utf-8').write('\n'.join(out))

# ---------------------------------------------------------------- sitemap
SKIP = ('ai_based/', 'ai_orig/')
seen, queue, pages = set(), ['index.html'], []
while queue:
    p = queue.pop(0)
    if p in seen or not os.path.isfile(p):
        continue
    seen.add(p)
    s = read(p)
    if re.search(r'<meta http-equiv="refresh"', s, re.I):
        continue                                   # a page that only forwards
    pages.append(p)
    s = re.sub(r'<!--.*?-->', '', s, flags=re.S)
    base = os.path.dirname(p)
    b = re.search(r'<base href="/([^"]*)"', s)
    if b:
        base = b.group(1).strip('/')
    for href in re.findall(r'<a\b[^>]*\bhref="([^"]+)"', s):
        if re.match(r'^(?:[a-z]+:|//|#)', href, re.I):
            continue
        path = urllib.parse.unquote(href.split('#')[0].split('?')[0])
        if not path:
            continue
        t = os.path.normpath(path.lstrip('/') if path.startswith('/') else os.path.join(base, path))
        if t.startswith('..'):
            continue
        if os.path.isdir(t):
            t = os.path.join(t, 'index.html')
        if t.lower().endswith(('.html', '.htm')) and not t.replace(os.sep, '/').startswith(SKIP):
            queue.append(t)
def address(p):
    p = p.replace(os.sep, '/')
    if p == 'index.html':
        return SITE
    return url(p[:-len('index.html')] if p.endswith('/index.html') else p)
sm = ['<?xml version="1.0" encoding="UTF-8"?>', '<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9">']
sm += ['  <url><loc>%s</loc></url>' % html.escape(address(p)) for p in pages]
sm += ['</urlset>', '']
open('sitemap.xml', 'w', encoding='utf-8').write('\n'.join(sm))
print('feed.xml: %d posts   sitemap.xml: %d pages' % (len(items), len(pages)))
