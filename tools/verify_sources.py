#!/usr/bin/env python3
"""Verify every source URL in a markdown doc actually resolves.

Subagent research is a self-report; a cited URL that 404s is a fabricated citation whether or not the research was
honest. This gate is the difference between "100 researched gaps" and "100 plausible-looking paragraphs".

Two bugs this gate had, both fixed after running it for real on docs/RESEARCH_100.md:

  1. The URL pattern excluded ")", so any URL containing balanced parentheses — Wikipedia's
     /wiki/Letterboxing_(filming), the advances.realtimerendering.com Penner deck — was truncated mid-path and
     reported as a 404. The doc was right; the checker was wrong. Parens are now allowed and only a trailing
     unbalanced ")" is trimmed.
  2. Some hosts answer 406 or 403 to curl while serving the same file to a browser. Counting a
     content-negotiation refusal as "dead" makes the gate cry wolf, and a gate that cries wolf gets ignored.
     403/406/429 count as reachable-but-refusing and are reported separately so they stay visible.

    python3 tools/verify_sources.py docs/RESEARCH_100.md [--json out.json] [--jobs 8]
"""
import concurrent.futures
import json
import re
import subprocess
import sys

URL = re.compile(r"https?://[^\s<>\"',]+")
REFUSING = {403, 406, 429}          # reachable, but the host will not serve curl
UA = ("Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) "
      "Chrome/126.0 Safari/537.36")


def trim(u):
    u = u.rstrip(".,;:")
    # keep balanced parens (Wikipedia titles); drop a trailing unbalanced one that markdown added
    while u.endswith(")") and u.count("(") < u.count(")"):
        u = u[:-1]
    return u


def probe(url, timeout=25):
    for method in ("HEAD", "GET"):
        try:
            out = subprocess.run(
                ["curl", "-sSL", "-o", "/dev/null", "-w", "%{http_code}", "--max-time", str(timeout),
                 "-A", UA, "-H", "Accept: text/html,application/pdf,*/*", "-X", method] +
                (["-r", "0-4096"] if method == "GET" else []) + [url],
                capture_output=True, text=True).stdout.strip()
            if out.isdigit():
                code = int(out)
                if code < 400 or code in REFUSING:
                    return code
        except Exception:
            pass
    return 0


def main():
    args = list(sys.argv[1:])
    path = "docs/RESEARCH_100.md"
    if args and not args[0].startswith("-"):
        path = args[0]
    jobs = 8
    for i, a in enumerate(args):
        if a == "--jobs" and i + 1 < len(args):
            jobs = int(args[i + 1])
    text = open(path).read()
    urls = []
    for m in URL.findall(text):
        u = trim(m)
        if u not in urls:
            urls.append(u)
    with concurrent.futures.ThreadPoolExecutor(max_workers=jobs) as ex:
        codes = list(ex.map(probe, urls))
    ok = refused = dead = 0
    for u, c in zip(urls, codes):
        if 200 <= c < 400:
            ok += 1
            tag = str(c)
        elif c in REFUSING:
            refused += 1
            tag = "%d*" % c
        else:
            dead += 1
            tag = str(c)
        print("%-5s %s" % (tag, u))
    n = len(urls)
    print("\n%d live, %d refusing curl (403/406/429, not counted dead), %d dead of %d (%.0f%% reachable)"
          % (ok, refused, dead, n, 100.0 * (ok + refused) / max(1, n)))
    if "--json" in args:
        out = args[args.index("--json") + 1]
        json.dump([{"url": u, "code": c} for u, c in zip(urls, codes)], open(out, "w"), indent=1)
    return 0 if dead == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
