# Adding stuff

Every page is plain HTML. Each list page has a comment at the top showing exactly what to copy.

| I want to add... | Edit this | How |
|---|---|---|
| A changelog line | `index.html` | Copy the commented `<li>` in the changelog, fill in date and words. Newest on top. |
| A new current favorite poem | `index.html` | Change the title in the `<h4>` (delete that line if there is none) and replace what's between the POEM START and POEM END comments. `<br/>` at the end of every line. |
| A question | `questions.html` | Copy the `<h2>` and `<p>` from the comment at the top. |
| An unsent letter | `unsent-letters.html` | Copy the `<h2>` and `<p>` from the comment at the top. |
| An opinion | `opinions.html` | Copy the `<li>` from the comment into the list. |
| Wisdom | `wisdom.html` | Copy the `<li>` from the comment into the list, newest on top. |
| A mania / psychosis / addiction thought | `mania-psychosis-addiction.html` | One line per thought inside the `<pre>`. "X is Y" lines link up automatically. |
| A meme | the `memes/` folder | Drop the file in (or a link in `memes/links.txt`), then run `python3 tools/build_memes.py`. |
| A shoutout | `shoutouts.html` | Copy the `<li>` from the comment into the list. |
| A famous person | `fame.html` | Copy the `<li>` from the comment into the list. |
| A poem | `poetry.html` | Inside the right `<section>`. New tab = new `<section id="...">` plus a link in the tabs at the top. |
| A link to one poem | nothing | Every poem title on `poetry.html` has a faint `#` after it (hover on a computer). Click it and copy the address: `poetry.html#its-nice-to-share`. The link is the title's words, so renaming a poem changes it; put `id="..."` on the heading to pin one. |
| A project | `programming.html` | Copy the `<h2>` and `<p>` from the comment at the top. `class="his"` marks your own quoted words, `data-by="agent"` marks lines the AI agents wrote; add `#who` to the address to see those outlined. |
| An anecdote | `anecdotes/` | Short: straight into `anecdotes/index.html`, an `<h2>` title and paragraphs. Long story: new page from `_template.html`, then link it in `anecdotes/index.html`. |
| A video | `videos.html` | Copy an `<h2>` line. Videos are listed there and nowhere else, except the speedrunning ones, which are also on `speedrunning/index.html`. |
| A game | `games.html` | Copy an `<h2>` and the `<p>` under it. |
| A blog post | `blog/index.html` | An `<h2 id="short-name">` and paragraphs. Ideas live in the TODO comment. Then run `python3 tools/build_feed.py` so the RSS feed and sitemap pick it up. |
| A poem | `poetry.html` | Into the tab it belongs to: an `<h1>` title, then the lines. |
| A new page anywhere | `sitemap.xml` | Run `python3 tools/build_feed.py`. It finds every page you can click to from the front page. |
| Which bots may visit | `robots.txt` | AI crawlers and agents are turned away, everything else is welcome. How to refresh the list is written at the top of the file. |
| A feeling | `feelings.html` | An `<h2>` and whatever under it. |
| Next year's resolutions | `resolutions/` | Copy `2027.html` to `2028.html`, change the year, link it from `thoughts.html`. |
| Whitespace in a poem or story | right in the text | `some text<gap=64/>oh<gap=256/>my` puts gaps sideways (a line is 1024 wide, so 512 is half; scales with the screen). `<gap=2>` alone on a line is 2 blank lines (never scales). Works on `poetry.html`, the Vane page and anything made from `_template.html`; other pages need `<script src="gap.js"></script>` before `</body>`. |
| A whole new page | `_template.html` | Copy it; instructions are inside. Pages are centered and use the full width of the screen. |
| A Vane seed (poem, video, idea) | `vane/index.html` | Copy a block from the comment at the top. Whatever is on this page is the truest canon. |
| A Vane short story, novella or game | `vane/_piece.html` | Copy it, write in the copy, then add a line to the right list at the bottom of `vane/index.html` (the lists are hidden until first used; each says how to switch it on). |
| A fact about Vane's world | `vane/bible.html` | Edit it by hand; how-to is in the comment at the top. |
| A card from playing in Vane (Neighborhood, Landmark, Resident, Event), or a rule change | `vane/play.html` | Copy a card block from the comment at the top. Cards nest: Residents inside Landmarks inside Neighborhoods. |
| A move at the playable Vane table | `vane/table-log.js` | Play on `vane/table.html`, then paste what its Save box gives you above the last line of the log (how-to at the top of the file). Typos can be fixed right in the log. |
| Vane AI session notes | `vane/working-with-ai.html` | Prompts are at the bottom. It has to stay in sync with the bible, so let the AI update it (the repo prompt on that page). |

Big videos eat the hosting's bandwidth allowance, so they're better on r2.julianjocque.com and linked from `memes/links.txt`.

The site is dark by default with a light toggle on the homepage. For colors in a page's own `<style>`, use the variables at the top of `style.css` (`var(--bg)`, `var(--card)`, `var(--line)`, `var(--text)` and friends) instead of hard-coded grays, or the page will only look right in one theme.
