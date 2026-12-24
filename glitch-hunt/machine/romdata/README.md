# machine/romdata: your own game file to plain JSON

(In progress. This first version is kept current while the tests are written.)

One command:

    python3 machine/romdata/extract.py YOUR_FILE.z64

It says in one sentence whether the file is the right version, then writes `index.json`, one JSON per scene and
`dyna.json` (moving objects) to `/tmp/claude-0/s/758334020455/scratchpad/romdata-out/`. It refuses any output folder
inside a git repository. No game file has been read with it yet.
