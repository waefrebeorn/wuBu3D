#!/bin/sh
# dup_gate: WU_DUP_TEST makes actor B wear actor A's exact look (doppelganger
# staging, GAPS BM). Proof: threesets frame 300 (classroom two-shot) -- the
# teal-shirt pixel share must rise sharply with the env on (B turns teal),
# and the renders must differ. One tell remains by design: A's per-actor cap
# panel does not copy, which is the impostor giveaway when staging.
set -eu
cd "$(dirname "$0")/.."
T=/tmp/wu/dupgate
mkdir -p "$T"
make -s threesets >/dev/null 2>&1
WU_DUP_TEST=1 timeout 300 ./threesets "$T/on.y4m" "$T/on.wav" --from=300 --to=304 >/dev/null 2>&1
timeout 300 ./threesets "$T/off.y4m" "$T/off.wav" --from=300 --to=304 >/dev/null 2>&1
ffmpeg -v error -y -i "$T/on.y4m" -frames:v 1 "$T/on.png"
ffmpeg -v error -y -i "$T/off.y4m" -frames:v 1 "$T/off.png"
OB=$(md5sum "$T/on.png" | cut -d' ' -f1)
FB=$(md5sum "$T/off.png" | cut -d' ' -f1)
[ "$OB" != "$FB" ] || { echo "dup_gate: FAIL renders identical (env inert?)"; exit 1; }
python3 - "$T/on.png" "$T/off.png" <<'PYEOF'
import subprocess, sys
def teal_share(path):
    raw = subprocess.run(['ffmpeg','-v','error','-i',path,'-f','rawvideo','-pix_fmt','rgb24','-'], capture_output=True).stdout
    n = len(raw)//3
    t = sum(1 for i in range(n) if raw[3*i+1] > raw[3*i] + 35 and raw[3*i+2] > raw[3*i] + 15 and raw[3*i+1] > 80)
    return t/n
on, off = teal_share(sys.argv[1]), teal_share(sys.argv[2])
print(f"dup_gate: teal share on={on:.3f} off={off:.3f} ratio={on/max(off,1e-9):.2f}")
if on < off * 1.4:
    print("dup_gate: FAIL teal share did not rise (B did not take A's look)")
    sys.exit(1)
print("dup_gate: PASS")
PYEOF
