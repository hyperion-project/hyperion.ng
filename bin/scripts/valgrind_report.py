#!/usr/bin/env python3
"""Summarise a Valgrind memcheck log, grouping records by the first frame in project code.

Usage: valgrind_report.py LOG [--root DIR] [--top N] [--all] [--out FILE]
"""
import argparse
import re
import sys
from collections import defaultdict, OrderedDict
from pathlib import Path

HEADER = re.compile(
    r"^==\d+== (?P<title>[\d,]+(?: \([\d,]+ direct, [\d,]+ indirect\))? bytes in [\d,]+ blocks (?:are|is) "
    r"(?:definitely|indirectly|possibly) lost.*"
    r"|Invalid (?:read|write|free).*|Conditional jump.*|Use of uninitialised.*"
    r"|Mismatched free.*|Syscall param.*|Source and destination overlap.*)$")
LOSS = re.compile(r"^([\d,]+)(?: \(([\d,]+) direct, ([\d,]+) indirect\))? bytes in ([\d,]+) blocks "
                  r"(?:are|is) (definitely|indirectly|possibly|still reachable) ")
FRAME = re.compile(r"^==\d+==\s+(?:at|by) 0x[0-9A-Fa-f]+: (?P<fn>.*?)(?: \((?:in )?(?P<loc>[^)]*)\))?$")
PREFIX = re.compile(r"^==\d+== ?")
THIRD_PARTY = ("qmdnsengine", "QMdnsEngine")


def num(text):
    return int(text.replace(",", ""))


def parse(path):
    records, cur = [], None
    for line_number, raw in enumerate(Path(path).read_text(errors="replace").splitlines(), 1):
        line = PREFIX.sub("", raw, count=1) if raw.startswith("==") else None
        if line is None:
            continue
        m = HEADER.match(raw)
        if m and not line.startswith((" ", "\t")):
            cur = {"title": line.strip(), "frames": [], "line": line_number}
            records.append(cur)
            continue
        if cur is None:
            continue
        fm = FRAME.match(raw)
        if fm:
            cur["frames"].append((fm.group("fn"), fm.group("loc") or ""))
        elif not line.strip():
            cur = None
    return records


class ProjectSources:
    def __init__(self, root):
        self.root = Path(root).resolve()
        self.by_name = defaultdict(list)
        for directory in ("src", "libsrc", "include", "dependencies/external/qmdnsengine"):
            for path in (self.root / directory).rglob("*"):
                if path.is_file() and path.suffix in (".c", ".cc", ".cpp", ".h", ".hpp"):
                    self.by_name[path.name].append(path.relative_to(self.root))

    def location(self, fn, loc):
        source = re.match(r"^(.*):(\d+)(?:\s.*)?$", loc)
        if source:
            path, line = source.groups()
            candidate = Path(path)
            if candidate.is_absolute():
                if candidate.is_relative_to(self.root):
                    return loc
            else:
                matches = [p for p in self.by_name.get(candidate.name, ())
                           if p.as_posix().endswith(candidate.as_posix())]
                if len(matches) == 1:
                    return f"{matches[0]}:{line} (matched by source name)"
        if any(t in fn or t in loc for t in THIRD_PARTY):
            return loc or "(qmdnsengine symbol)"
        return None


def classify(rec):
    m = LOSS.match(rec["title"])
    if m:
        return m.group(5), num(m.group(1)), num(m.group(4))
    kind = rec["title"].split(" of size")[0].split(" depends")[0]
    return kind, 0, 1


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("log")
    ap.add_argument("--root", default=str(Path(__file__).resolve().parents[2]))
    ap.add_argument("--top", type=int, default=25)
    ap.add_argument("--all", action="store_true", help="include records without project frames")
    ap.add_argument("--out")
    a = ap.parse_args()

    records = parse(a.log)
    sources = ProjectSources(a.root)
    groups = OrderedDict()
    foreign = {}
    for rec in records:
        kind, size, blocks = classify(rec)
        first = next(((fn, resolved) for fn, loc in rec["frames"]
                      if (resolved := sources.location(fn, loc)) is not None), None)
        if first:
            key = (kind, first[0], first[1])
            g = groups.setdefault(key, {"count": 0, "bytes": 0, "blocks": 0, "rec": rec})
            g["count"] += 1
            g["bytes"] += size
            g["blocks"] += blocks
        else:
            top = next((fn for fn, _ in rec["frames"] if "???" not in fn and "vg_replace" not in fn), "?")
            g = foreign.setdefault((kind, top), {"count": 0, "bytes": 0})
            g["count"] += 1
            g["bytes"] += size

    out = [f"# Valgrind report for `{a.log}`", "",
           f"{len(records)} records; {len(groups)} distinct project/qmdnsengine origins; "
           f"{sum(g['count'] for g in foreign.values())} records without identified project frames.", "",
           " ".join(("Project frames show allocation or error context, not necessarily the cause.",
                     "Source-name matches are heuristic; verify ambiguous or external frames in the full log.",
                     "Indirectly lost bytes may also be included in a definite loss record's total.")), ""]
    ranked = sorted(groups.items(), key=lambda kv: (-kv[1]["bytes"], -kv[1]["count"]))
    out.append("## Origins in project code (largest first)\n")
    for i, ((kind, fn, loc), g) in enumerate(ranked[:a.top], 1):
        out.append(f"### {i}. {kind}: `{fn}`\n- location: `{loc}`\n- records: {g['count']}, "
                   f"bytes: {g['bytes']:,}, blocks: {g['blocks']:,}")
        out.append(f"- example: log line {g['rec']['line']}, {g['rec']['title']}")
        out.append("- stack (project frames marked `>>`):\n\n```")
        for f_fn, f_loc in g["rec"]["frames"][:30]:
            resolved = sources.location(f_fn, f_loc)
            mark = ">>" if resolved is not None else "  "
            out.append(f"{mark} {f_fn}  [{resolved or f_loc}]")
        out.append("```\n")
    if a.all and foreign:
        out.append("## Records without identified project frames\n")
        for (kind, top), g in sorted(foreign.items(), key=lambda kv: -kv[1]["bytes"])[:a.top]:
            out.append(f"- {kind}: `{top[:120]}` x{g['count']} ({g['bytes']:,} bytes)")
    text = "\n".join(out) + "\n"
    if a.out:
        Path(a.out).write_text(text)
        print(f"Report written to {a.out}")
    print(text if not a.out else "\n".join(out[:4]))
    return 0


if __name__ == "__main__":
    sys.exit(main())
