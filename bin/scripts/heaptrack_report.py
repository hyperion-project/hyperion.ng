#!/usr/bin/env python3
"""Summarise heaptrack leaks/peaks, grouped by the first frame in project code.

Works without the heaptrack GUI (e.g. on Wayland): reads a heaptrack data file via
`heaptrack_print -m 0` and prints Markdown similar to valgrind_report.py.

Usage: heaptrack_report.py DATAFILE [--root DIR] [--mode leaks|peaks|allocators] [--top N] [--out FILE]
"""
import argparse
import re
import subprocess
import sys
from collections import OrderedDict
from pathlib import Path

HEAD = re.compile(r"^(?P<size>[\d.]+[KMGTP]?B?)\s+(?:peak memory consumed|leaked|allocated|temporary allocations)"
                  r"(?: over| from)?\s*(?P<calls>\d+)? ?(?:calls|allocations)?")
UNITS = {"": 1, "B": 1, "K": 1024, "M": 1024**2, "G": 1024**3, "T": 1024**4, "P": 1024**5}
THIRD_PARTY = ("qmdnsengine", "QMdnsEngine")
OPTIONS = {"leaks": ["-l", "1", "-p", "0", "-a", "0", "-T", "0"],
           "peaks": ["-l", "0", "-p", "1", "-a", "0", "-T", "0"],
           "allocators": ["-l", "0", "-p", "0", "-a", "1", "-T", "0"]}
SECTION = {"leaks": "MEMORY LEAKS", "peaks": "PEAK MEMORY CONSUMERS", "allocators": "MOST CALLS TO ALLOCATION FUNCTIONS"}


def to_bytes(text):
    m = re.match(r"([\d.]+)([KMGTP]?)B?$", text)
    return int(float(m.group(1)) * UNITS[m.group(2)]) if m else 0


def run_print(datafile, mode):
    cmd = ["heaptrack_print", "-m", "0", "-n", "100000", "-f", datafile]
    cmd += [a for pair in zip(OPTIONS[mode][::2], OPTIONS[mode][1::2]) for a in pair]
    return subprocess.run(cmd, capture_output=True, text=True, check=True).stdout


def parse(text, mode):
    records, cur, in_section = [], None, False
    for line in text.splitlines():
        if line.strip() in SECTION.values():
            in_section = line.strip() == SECTION[mode]
            cur = None
            continue
        if not in_section:
            continue
        if line and not line.startswith(" "):
            m = HEAD.match(line)
            if m:
                cur = {"size": to_bytes(m.group("size")), "label": line.strip(), "frames": []}
                records.append(cur)
            else:
                cur = None
        elif cur is not None and line.strip():
            s = line.strip()
            if line.startswith("    ") and (s.startswith("at ") or s.startswith("in ")) and cur["frames"]:
                key = "at" if s.startswith("at ") else "in"
                cur["frames"][-1][key] = s[3:]
            elif not (s.startswith("at ") or s.startswith("in ")):
                cur["frames"].append({"fn": s, "at": "", "in": ""})
    return records


def is_project(frame, root):
    return root in frame["at"] or any(t in frame["fn"] or t in frame["at"] for t in THIRD_PARTY)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("datafile")
    ap.add_argument("--root", default=str(Path(__file__).resolve().parents[2]))
    ap.add_argument("--mode", choices=OPTIONS, default="leaks")
    ap.add_argument("--top", type=int, default=25)
    ap.add_argument("--all", action="store_true", help="also list records without project frames")
    ap.add_argument("--out")
    a = ap.parse_args()

    records = parse(run_print(a.datafile, a.mode), a.mode)
    groups, foreign = OrderedDict(), {}
    for rec in records:
        # frames are printed innermost-first, so the first project frame is the nearest owner
        first = next((f for f in rec["frames"] if is_project(f, a.root)), None)
        if first:
            g = groups.setdefault((first["fn"], first["at"]), {"count": 0, "bytes": 0, "rec": rec})
            g["count"] += 1
            g["bytes"] += rec["size"]
        else:
            top = next((f["fn"] for f in rec["frames"]), "?")
            g = foreign.setdefault(top, {"count": 0, "bytes": 0})
            g["count"] += 1
            g["bytes"] += rec["size"]

    out = [f"# Heaptrack {a.mode} report for `{a.datafile}`", "",
           f"{len(records)} records; {len(groups)} distinct project/qmdnsengine origins; "
           f"{sum(g['count'] for g in foreign.values())} records without project frames.", "",
           "## Origins in project code (largest first)", ""]
    for i, ((fn, loc), g) in enumerate(sorted(groups.items(), key=lambda kv: -kv[1]["bytes"])[:a.top], 1):
        out.append(f"### {i}. `{fn[:140]}`\n- location: `{loc}`\n- records: {g['count']}, bytes: {g['bytes']:,}")
        out.append(f"- {g['rec']['label']}\n- stack, innermost first (project frames marked `>>`):\n\n```")
        for f in g["rec"]["frames"][:30]:
            out.append(f"{'>>' if is_project(f, a.root) else '  '} {f['fn'][:140]}  [{f['at'] or f['in']}]")
        out.append("```\n")
    if a.all and foreign:
        out.append("## Records without project frames\n")
        for top, g in sorted(foreign.items(), key=lambda kv: -kv[1]["bytes"])[:a.top]:
            out.append(f"- `{top[:120]}` x{g['count']} ({g['bytes']:,} bytes)")
    text = "\n".join(out) + "\n"
    if a.out:
        Path(a.out).write_text(text)
        print(f"Report written to {a.out}")
    else:
        print(text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
