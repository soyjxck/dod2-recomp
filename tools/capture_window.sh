#!/usr/bin/env bash
# Screenshot just the running game window (works while it's in the
# background). For macOS; on Windows use tools/capture_window.ps1.
# usage: tools/capture_window.sh out.png [process name]
set -euo pipefail
OUT="${1:-frame.png}"
NAME="${2:-drakengard2}"
WID=$(NAME="$NAME" swift -e '
import CoreGraphics
import Foundation
let name = ProcessInfo.processInfo.environment["NAME"] ?? "drakengard2"
let list = CGWindowListCopyWindowInfo([.optionAll], kCGNullWindowID) as! [[String: Any]]
for w in list where (w["kCGWindowOwnerName"] as? String) == name {
    if let b = w["kCGWindowBounds"] as? [String: Any], let h = b["Height"] as? Double, h > 100 {
        print(w["kCGWindowNumber"]!); break
    }
}')
[ -n "$WID" ] || { echo "game window not found" >&2; exit 1; }
screencapture -x -o -l "$WID" "$OUT"
echo "$OUT"
