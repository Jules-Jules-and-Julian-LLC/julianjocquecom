#!/bin/bash
cd /home/user/julianjocquecom/glitch-hunt/audit && mkdir -p verified_keep && for f in verified/*.json; do [ -f "$f" ] || continue; h=$(md5sum "$f" | cut -c1-8); b=$(basename "$f" .json); [ -f "verified_keep/$b.$h.json" ] || cp "$f" "verified_keep/$b.$h.json"; done
