# Pixel-LLM 2.98M tok/s claim — intake note (2026-12-08)

Source: @heynegix `2130236897956073564` (photo post, user-supplied link).
Author's own caveat: unverified, "possibility stage" (まだ確認とかしてない —
haven't checked yet), results from their own environment.

## The table (transcribed)

| Method | Size | Measured speed (BPE-converted) | vs normal LLM | Notes |
|---|---|---|---|---|
| Normal LLM (comparison) | 71M | ~26k tok/s | 1x | OOMs on VRAM quickly |
| Pixel-LLM (with text generation) | 47M | ~210k tok/s | ~8x | Trainable to write text as-is |
| Pixel-LLM (pretrain-specialized JEPA) | 48M | ~960k tok/s | ~37x | Only 1.8 GB VRAM, ~1M tok/s |
| Pixel-LLM (ultra-small, pretrain-specialized) | 4.7M | ~2.98M tok/s | (—) | Breaks 1M tok/s by ~3x, VRAM 0.56 GB |

## Assessment (researched)

- This "Pixel-LLM" is the author's hobby experiment with pixel-rendered
  text transformers, NOT the public Pixel-LLM family (ByteDance Sa2VA
  multimodal grounding; danfking/pixel-llm sprite generator; MIXAR
  116M-477M pixel LMs, arXiv 2604.11575). No repo/link in the post.
- The headline rate is BPE-converted: one pixel patch step covers many
  BPE tokens, so the figure is throughput-equivalents, not single-stream
  decode latency. Tiny parameter counts (4.7M-48M) + wide batching make
  the raw step rate plausible; the JEPA-pretrain-specialized rows skip
  full text decoding, which is where the extra ~4.5x comes from.
- Same shape as our own speed programme: shrink per-step work
  (register f16, tiling, tiny TTS §DQ PiVo-1.4M at 6.3 ms TTFA) and the
  throughput numbers explode. Nothing here changes renderer work; filed
  as a claim record. Unverified by author's admission — treat as
  possibility-stage, not measured fact.
