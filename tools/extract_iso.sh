#!/usr/bin/env bash
# Extract the retail disc (Drakengard 2 USA, SLUS-21373) into game/.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
ISO="${1:?usage: tools/extract_iso.sh /path/to/Drakengard2.iso}"
mkdir -p "$ROOT/game"
bsdtar -xf "$ISO" -C "$ROOT/game"
chmod -R u+w "$ROOT/game"
EXPECTED=17b982ee72c7ff7d922d05576555c5c0dd0aebb6
ACTUAL=$(shasum "$ROOT/game/SLUS_213.73" | cut -d' ' -f1)
[ "$ACTUAL" = "$EXPECTED" ] && echo "SLUS_213.73 OK" || echo "WARNING: SLUS_213.73 sha1 $ACTUAL != $EXPECTED (different build?)"
