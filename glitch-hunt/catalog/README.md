
## Half A (known-a): movement and collision, skips and sequence breaks, Epona

- `known-a.json`: array of objects with keys name, aliases, versions, do, effect, cause, code_refs (`file:function`,
  paths relative to the decomp root), year, sources, category, plus an extra `confidence` key (same idea as half B):
  `search-confirmed` = steps/effect taken from a web-search summary on 2026-12-24; `fetched-list` = taken from a randomizer
  trick list actually read from GitHub; `name-only` = a name and a source, steps not retrieved.
- `known-a.md`: the same list grouped by category, then the community source list with what could not be reached, and gaps.
- `build_known_a.py`: the single source of truth; regenerates both files. Run `python3 build_known_a.py`
  (optional `--decomp <path>`, default /home/user/zeldaret/mm). No ROM needed. It checks every code_ref (file exists and the
  function is declared in it) and drops and prints any that fail; the last run dropped 0.
- Wording convention in `cause`: "Community:" = as stated by a source; "Decomp (read):" = I read that code in the US decomp and
  the sentence describes what it does; "Decomp:" without "(read)" = a pointer to where to look, from grep only; "Inference:" and
  "Unexplained" mean what they say.
- Numbers from the last run are printed by the script (entries per category, entries with code refs, with a year, causes
  marked unexplained) and repeated in the final report of the agent that built it.
- Overlap with half B is deliberate for about 25 names (ISG, SRM, index warp, 0th Day, time stop, action swap, the Epona owl
  save family); half A carries the movement/skip/Epona view and, where read, the code cause.
- Not done: no community page was opened directly (zeldaspeedruns.com, tasvideos.org and zeldawiki.wiki were refused by the
  network; no other hosts were tried), so steps come from search summaries and can be incomplete or slightly wrong. Nothing
  was tested on a ROM or emulator. Version fields are community statements, and the decomp read is the US build only.
  ScriptersWar's database (200+ entries) is only partly covered. Years are known for few entries.

## Half B (known-b): items, warps/saves, memory, 2022+ finds

- `known-b.json`: 127 entries, keys name, aliases, versions, do, effect, cause, code_refs, year, sources, category, plus
  an extra `confidence` key (`search-confirmed` = stated in a web search summary retrieved on 2026-12-24;
  `recalled-unverified` = from general knowledge, no source checked).
- `known-b.md`: the same list grouped by category, plus the source list and which could not be reached.
- `build_known_b.py`: regenerates both (`python3 build_known_b.py /home/user/zeldaret/mm`). It resolves each function name
  to its defining file in the decomp and drops names it cannot find; the last run reported 0 unresolved.
- Verified: 127 entries, 115 with a source URL, 84 with code refs (all resolve to a real definition). Six cause claims were
  checked line-by-line in the decomp (bottle slot write, owl-save flag clear, grotto entrance table, Deku guard spawn index,
  per-file lottery/bomber codes, Bunny Hood check in the postman game).
- Not done: no community page was opened directly (network blocked them); descriptions come from search summaries, so many
  entries have partial steps or "Unknown" causes, and about 25 are name-only. Years are missing for most. Other cause text
  is inference and should be treated as a lead, not a citation.
