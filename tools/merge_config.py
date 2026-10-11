#!/usr/bin/env python3
"""Build work/recomp.toml for ps2_recomp from the project's config pieces.

  config/drakengard2.toml     hand-edited base config (wins on conflicts)
  config/sdk_stubs.toml      SDK functions identified by ps2_analyzer's SCE
                             signature database, bound to runtime HLE handlers
  config/entry_points.toml   entry points from tools/prepare_function_map.py

Paths are rewritten to the cleaned function map and the staging output dir.
`sdk_exclude` in drakengard2.toml [general] lists SDK names (shell-style
patterns, e.g. "sceVu0*") to leave recompiled.
"""
import tomllib
from fnmatch import fnmatchcase
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
base = tomllib.loads((ROOT / "config/drakengard2.toml").read_text())
sdk = tomllib.loads((ROOT / "config/sdk_stubs.toml").read_text())
entries = tomllib.loads((ROOT / "config/entry_points.toml").read_text())

general = base["general"]
exclude = list(general.pop("sdk_exclude", []))


def address_of(selector):
    return int(selector.split("@", 1)[1], 16) if "@" in selector else None


stubs = list(general.get("stubs", []))
bound = {address_of(s) for s in stubs} - {None}
added = excluded = 0
for s in sdk["stubs"]:
    name, addr = s.split("@", 1)[0], address_of(s)
    if addr in bound:
        continue
    if any(fnmatchcase(name, pattern) for pattern in exclude):
        excluded += 1
        continue
    stubs.append(s)
    bound.add(addr)
    added += 1
general["stubs"] = stubs
general["output"] = "work/recompiled.new"
general["ghidra_output"] = "work/functions.csv"
entry_points = [e for e in entries["entry_points"] if int(e, 16) not in bound]


def fmt(value):
    if isinstance(value, bool):
        return "true" if value else "false"
    if isinstance(value, (int, float)):
        return str(value)
    if isinstance(value, str):
        return '"' + value.replace("\\", "\\\\").replace('"', '\\"') + '"'
    if isinstance(value, list):
        return "[\n" + "".join(f"  {fmt(v)},\n" for v in value) + "]"
    if isinstance(value, dict):
        return "{ " + ", ".join(f"{k} = {fmt(v)}" for k, v in value.items()) + " }"
    raise TypeError(type(value))


out = [f"entry_points = {fmt(entry_points)}", "", "[general]"]
out += [f"{k} = {fmt(v)}" for k, v in general.items()]
for table, values in base.items():
    if table == "general":
        continue
    out += ["", f"[{table}]"]
    out += [f"{k} = {fmt(v)}" for k, v in values.items()]

(ROOT / "work").mkdir(exist_ok=True)
(ROOT / "work/recomp.toml").write_text("\n".join(out) + "\n")
print(f"work/recomp.toml: {len(stubs)} stubs ({added} SDK, {excluded} excluded), {len(entry_points)} entry points")
