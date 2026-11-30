#!/usr/bin/env python3
"""lilypad coverage — every registered link, and whether we have studied it.

The user's complaint is that hundreds of links were sent and only a few were read. This answers it with a number
instead of a feeling: every x/twitter link in every SOURCES.md across the repos, matched against the intake record and
against local study artefacts, written to one table.

    python3 tools/lilypad_coverage.py            # table to docs/LILYPAD_COVERAGE.tsv + summary
"""
import glob
import json
import os
import re
import sys

ROOTS = [
    "/opt/data/work/wubutv-network",
    "/opt/data/shitpost-box/repos/WUBUMV",
    "/opt/data/work/wubu3d",
]
INTAKE = [
    "/opt/data/work/wubu3d/docs/REF_INTAKE.json",
    "/opt/data/work/wubutv-network/docs/REF_INTAKE.json",
]
OUT = "/opt/data/work/wubu3d/docs/LILYPAD_COVERAGE.tsv"


def main():
    links = {}
    for root in ROOTS:
        for pad in glob.glob(os.path.join(root, "**", "SOURCES.md"), recursive=True):
            txt = open(pad, errors="ignore").read()
            for m in re.findall(r"https?://(?:x|twitter)\.com/[^\s\)\]\"<>]+", txt):
                url = m.rstrip(".,;")
                links.setdefault(url, []).append(os.path.basename(os.path.dirname(pad)))

    intake = {}
    for path in INTAKE:
        if not os.path.exists(path):
            continue
        try:
            data = json.load(open(path))
        except Exception:
            continue
        items = data.get("references", data) if isinstance(data, dict) else data
        if isinstance(items, list):
            for it in items:
                if isinstance(it, dict) and it.get("url"):
                    intake[it["url"]] = it
    # a local study artefact named after the post id also counts as studied
    studied_ids = set()
    for root in ROOTS:
        for f in glob.glob(os.path.join(root, "**", "*"), recursive=True):
            base = os.path.basename(f)
            if re.fullmatch(r"\d{15,20}", base) or re.fullmatch(r"\d{15,20}\.\w+", base):
                studied_ids.add(re.match(r"\d{15,20}", base).group(0))

    rows = []
    for url, pads in sorted(links.items()):
        pid = url.rstrip("/").split("/")[-1]
        have = "intake" if url in intake else ("artefact" if pid in studied_ids else "no")
        rows.append((pid, have, ",".join(sorted(set(pads))), url))

    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with open(OUT, "w") as fh:
        fh.write("post_id\tstudied\tpad\turl\n")
        for r in rows:
            fh.write("\t".join(r) + "\n")

    n = len(rows)
    k = sum(1 for r in rows if r[1] != "no")
    print(f"registered {n}, studied {k}, owed {n - k}")
    print(f"wrote {OUT}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
