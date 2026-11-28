#!/usr/bin/env python3
"""Verify every source URL in docs/RESEARCH_100.md actually resolves.

Subagent research is a self-report; a cited URL that 404s is a fabricated citation whether or not the
research was honest. This gate is the difference between "100 researched gaps" and "100 plausible-looking
paragraphs". Anything below 95% live gets the doc sent back, not shipped.

    python3 tools/verify_sources.py docs/RESEARCH_100.md [--json out.json]
"""
import json
import re
import subprocess
import sys

URL = re.compile(r"https?://[^\s)\]<>\"',]+")


def head(url, timeout=25):
    """Return (status, final_url). Follows redirects; falls back to GET when a host rejects HEAD."""
    for method in ("HEAD", "GET"):
        try:
            out = subprocess.run(
                ["curl", "-sSL", "-o", "/dev/null", "-w", "%{http_code} %{url_effective}",
                 "--max-time", str(timeout), "-A",
                 "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/126 Safari/537.36",
                 "-X", method] + (["-r", "0-2048"] if method == "GET" else []) + [url],
                capture_output=True, text=True).stdout.strip().split(" ", 1)
            if out and out[0].isdigit():
                code = int(out[0])
                if code < 400 or code in (403, 405, 429):
                    return code, (out[1] if len(out) > 1 else url)
        except Exception:
            pass
    return 0, url


def main():
    path = sys.argv[1] if len(sys.argv) > 1 else "docs/RESEARCH_100.md"
    text = open(path).read()
    urls = []
    for u in URL.findall(text):
        u = u.rstrip(".,;:")
        if u not in urls:
            urls.append(u)
    results = []
    for u in urls:
        code, final = head(u)
        results.append({"url": u, "code": code, "final": final,
                        "ok": 200 <= code < 400 or code in (403, 429)})
        print("%-4s %s" % (code or "ERR", u))
    ok = sum(1 for r in results if r["ok"])
    print("\n%d/%d live (%.0f%%)" % (ok, len(results), 100.0 * ok / max(1, len(results))))
    if len(sys.argv) > 3 and sys.argv[2] == "--json":
        json.dump(results, open(sys.argv[3], "w"), indent=1)
    return 0 if ok >= 0.95 * len(results) else 1


if __name__ == "__main__":
    sys.exit(main())
