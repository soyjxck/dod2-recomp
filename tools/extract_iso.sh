#!/usr/bin/env bash
# Extract the retail disc (Drakengard 2 USA, SLUS-21373) into game/. For macOS
# (bsdtar, shasum); on Windows use tools/extract_iso.ps1.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
ISO="${1:?usage: tools/extract_iso.sh /path/to/Drakengard2.iso}"
mkdir -p "$ROOT/game"
bsdtar -xf "$ISO" -C "$ROOT/game"
chmod -R u+w "$ROOT/game"
EXPECTED=17b982ee72c7ff7d922d05576555c5c0dd0aebb6
ACTUAL=$(shasum "$ROOT/game/SLUS_213.73" | cut -d' ' -f1)
if [ "$ACTUAL" = "$EXPECTED" ]; then
    echo "SLUS_213.73 OK"
else
    # The port is made for one release: another one's code is not what config/ maps.
    echo "SLUS_213.73 sha1 $ACTUAL is not $EXPECTED: this is not the US release the port is made for" >&2
    exit 1
fi
