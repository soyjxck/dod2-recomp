#!/usr/bin/env bash
# Screenshot just the running game window (works while it's in the background).
# usage: tools/capture_window.sh out.png
set -euo pipefail
OUT="${1:-frame.png}"
WID=$(swift -e '
import CoreGraphics
let list = CGWindowListCopyWindowInfo([.optionAll], kCGNullWindowID) as! [[String: Any]]
for w in list where (w["kCGWindowOwnerName"] as? String) == "drakengard2" && ((w["kCGWindowName"] as? String) ?? "").hasPrefix("PS2-Recomp") {
    if let b = w["kCGWindowBounds"] as? [String: Any], let h = b["Height"] as? Double, h > 100 {
        print(w["kCGWindowNumber"]!); break
    }
}')
[ -n "$WID" ] || { echo "game window not found" >&2; exit 1; }
screencapture -x -o -l "$WID" "$OUT"
echo "$OUT"
