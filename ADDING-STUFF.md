# Adding stuff

Every page is plain HTML. Each list page has a comment at the top showing exactly what to copy.

| I want to add... | Edit this | How |
|---|---|---|
| A changelog line | `index.html` | Copy the commented `<li>` in the changelog, fill in date and words. Newest on top. |
| An opinion | `opinions.html` | Copy the `<li>` from the comment into the list. |
| Wisdom | `wisdom.html` | Copy the `<li>` from the comment into the list, newest on top. |
| A mania / psychosis / addiction thought | `mania-psychosis-addiction.html` | One line per thought inside the `<pre>`. "X is Y" lines link up automatically. |
| A meme | the `memes/` folder | Drop the file in (or a link in `memes/links.txt`), then run `python3 tools/build_memes.py`. |
| A famous person | `fame.html` | Copy a `<tr>` row: person, number (`?` if unknown). |
| A poem | `poetry.html` | Inside the right `<section>`. New tab = new `<section id="...">` plus a link in the tabs at the top. |
| A story | `stories/` | Long: new page from `_template.html`, then link it in `stories/index.html`. Short anecdote: straight into `stories/index.html`. |
| A blog post | `blogs/index.html` | An `<h2>` and paragraphs. Ideas live in the TODO comment. |
| A feeling | `feelings.html` | An `<h2>` and whatever under it. |
| Next year's resolutions | `resolutions/` | Copy `2027.html` to `2028.html`, change the year, link it from `thoughts.html`. |
| A whole new page | `_template.html` | Copy it; instructions are inside. |
| The Vane bible | `vane/index.html` | It's a snapshot of the Claude doc. Ask Claude to refresh it. |

Big videos eat the hosting's bandwidth allowance, so they're better on r2.julianjocque.com and linked from `memes/links.txt`.
