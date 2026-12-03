# The volume, measured (2026-12-03)

Not a guess at what fills it — `statvfs`, `du -x`, `find -size`, and a 64 MiB write test.

## Device

- `/dev/vdc` on `/opt/data`: ext2/ext3 superblock, block size **4096 B**, 6,402,617 blocks → 24.42 GiB total.
- Inodes: **1,638,400 total, 196,977 used (13 %)** — inode exhaustion is not the risk here, bytes are.
- Free: 7.04 GiB; used 16.12 GiB per `statvfs` (65 %). `df` prints 17G/25G (70 %) because it counts the
  reserved 5 % as used. **The guard uses `statvfs` — so its number reads ~5 points lower than `df`.**
- Write throughput, 64 MiB with `fsync`: **66.1 MB/s** on `/opt/data`, 81.4 MB/s on `/tmp`.
  At that rate a 2.33 GB film y4m takes ~35 s of pure disk time — the render is the cost, not the write.

## Where the 16 GiB goes

- `shitpost-box` **9.3 G** — pylibs 4.5 G (torch CPU wheel 420 M, faster-whisper blob 1.5 G), blender-5.3 1.3 G,
  voices 1.3 G (rumble model 970 M + ctc head 341 M), repos 866 M, pw-browsers 700 M.
- `.cache` **2.4 G** — huggingface hub 1.8 G, pip 415 M, hermes-pycache 248 M.
- `work` **2.3 G** — renders, refs (230 M), ident (477 M), wubu3d source+frames (149 M).
- `state.db` **611 M** — agent session history; grows every turn and is not disposable.
- `installs` 671 M, `models` 398 M, `.agent-reach` 229 M, `cache` 155 M, `skills` 39 M, `logs` 25 M.

Largest single files: faster-whisper blob 1.5 G, rumble model 970 M, `state.db` 611 M, two HF blobs at 577 M,
one at 461 M, `libtorch_cpu.so` 420 M, ctc head 341 M.

## What actually grows without being asked

1. **Film y4m dumps** — 2.76 MB per 720×1280 frame, 2.33 GB per 843-frame film. These belong in `/tmp`;
   the rule is "render to /tmp, master to /opt/data".
2. **Stray dumps in the working tree** — a bare `./thegreen 48 51` wrote 1.4 GB into files named for its
   arguments. The guard's stray pass exists because of that specific failure.
3. **Regenerated caches** — pip, HF hub, uv, python bytecode: ~2.4 G of it can be re-downloaded on demand.
4. **Render version sprawl** — every iteration leaves a master; the newest few are the deliverable.

## The guard (tools/disk_guard.c)

C11, no dependencies beyond libc, ~22 KB. Reads `statvfs`, and only when the volume is above the
**high-water mark (85 %)** does it purge — in tiers — until it is back under **target (75 %)**:

1. `cache/scratch`, `cache/videos`, `cache/web` — pure scratch.
2. Stray `.y4m` / `.tmp` / `.part` files anywhere under the root that are >1 MB and not protected.
3. Renders beyond the newest 6.
4. `.cache/pruned`, `.cache/pip`, `.cache/hermes-pycache`, `.cache/uv`.
5. Only past **hard (92 %)**: `.cache/huggingface/hub` (1.8 G, re-downloadable).

It refuses to touch: `shitpost-box`, `skills`, `profiles`, `.secrets`, `models`, `installs`, `.hermes`,
`state.db`, `logs`, `.git`, and the `src/ tools/ films/ docs/ specs/ tests/ assets/ sb/` of wubu3d,
`work/wubu3d_git`, and `work/refs`. Every deletion is appended to `logs/disk_guard.log` with its byte count.

```
disk_guard                        # measure, purge only if over 85%
disk_guard --dry                  # say what it would do, delete nothing
disk_guard --high 80 --target 70  # tighter policy for a working session
```

Exit codes: 0 under the mark, 3 purged and now under target, 4 purged everything allowed and **still**
over the hard mark (needs a human), 1 cannot stat the root, 2 usage.

Tested against a sandbox root with junk, a protected `.y4m`, and 8 fake masters: it purged the scratch,
pruned the 4 oldest renders, and left the protected file and the real render directory alone. The first
two test runs *did* cut into the real `work/renders` — the `--root` flag was ignored by the render pruner
and relative paths started with `/`, so every protection prefix failed to match. Both are fixed, and the
lesson is in `docs/RENDER_PITFALLS.md`: **a destructive tool gets tested with `--dry` first and on a
sandbox root second, never on the live tree first.**
