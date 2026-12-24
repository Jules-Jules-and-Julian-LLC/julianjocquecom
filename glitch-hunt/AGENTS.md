# Glitch hunt: shared rules for every agent

Project: a machine that searches The Legend of Zelda: Majora's Mask (N64, US) for new glitches, for the owner of this repo
(a glitch finder since 2005). Work lives in /home/user/julianjocquecom/glitch-hunt/ on branch claude/big-bets-3w4g5h.

- The game's rebuilt source (community decompilation, read-only, never modify, never copy wholesale into this repo): /home/user/zeldaret/mm
  Address tables for the US ROM: /home/user/zeldaret/mm/tools/disasm/n64-us/ . Docs: /home/user/zeldaret/mm/docs
- NO ROM is available yet. The owner will supply their own copy later. NEVER download, search for or request a commercial ROM
  or any copyrighted game data from anywhere. Everything must be built so it works the moment a ROM path is given
  (expected file: a US N64 Majora's Mask image; the decomp's baseroms/n64-us/ folder documents the checksum it expects).
- Third-party code you clone or build goes under /home/user/ext/ (not in the repo). Public GitHub clones work anonymously:
  `GIT_LFS_SKIP_SMUDGE=1 git clone --depth 1 <url> /home/user/ext/<name>`. apt and pip installs are fine. The network only
  allows common package hosts and GitHub; if a host is refused, use another source, do not fight it.
- Only your own code, scripts, notes and results go in the repo, under the subfolder you are given. Keep files small (no binaries,
  no build outputs, nothing over 1 MB). Do not git commit or push; the coordinator does that.
- Other agents are working in sibling folders at the same time. Stay in yours. The machine has 4 cores and 15 GB RAM shared
  by everyone: use at most 2 cores for builds (`make -j2`) and do not leave processes running when you finish.
- Never put the owner's name, email or site into web searches or outside requests.
- Be honest in what you report: say exactly what ran and what did not, with the commands. Made-up data and stand-in ROMs are
  for testing plumbing only and must be labelled as such.
- Finish with a README.md in your folder: what exists, how to run it, what was verified (with numbers), what is not done.
