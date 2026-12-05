# Media index — everything visual lives on Hugging Face, text lives here

**Rule:** media (stills, contact sheets, renders, footage) goes to the Hugging Face dataset; this repository carries text
only. Every media file has a describing `.md` **beside it on Hugging Face**, not just here.

Dataset: **<https://huggingface.co/datasets/WaefreBeorn/wubu3d-media>**

## What is up there

| Path | Bytes | What it is |
|---|---|---|
| `stills/storyboard_nine_lines.png` | 1,090,948 | Nine stills, one per line of twobit. Proves every shot was the same two-shot from above. |
| `stills/arrival_beat.png` | 364,192 | "He was already waiting when I got there" — the first line that is a visible event (mark → to). |
| `stills/boarding_beat.png` | 345,439 | "I got on. He stayed at the stop." — after the separation-clamp fix, the stranger is left alone in frame. |
| `stills/closeup_size_078.png` | 231,006 | "He turned his head about an inch." at size 0.78 — first legible face. |
| `reference_studies/twelve_reference_thumbnails.png` | 609,312 | Twelve post thumbnails: the target look is a big readable silhouette, big eyes, solid hair, one warm key. |
| `reference_studies/peas_context_sheet.png` | 1,343,758 | "We Sleep On Ten Thousand Mattresses" — nine sets in 140 s, one gold word per shot. |
| `reference_studies/memory_context_sheet.png` | 2,130,846 | "Every Memory Has a Price" — ten sets in 78 s, props given their own close shots, lamp/neon light. |
| `reference_studies/prompt_workflow_sheet.png` | 226,555 | The Blender/Sonic workflow post; the teaching is in its thread (rule 06). |
| `renders/twobit_v7.mp4` | 1,626,420 | The full 25.9 s cut as rendered before the staging work — the "before". |

Each `.png`/`.mp4` has `<name>.md` next to it on the dataset: what is in the frame, what it proves, and the provenance
(post id, resolution, duration, frame numbers).

## How to fetch one

```
curl -L -O https://huggingface.co/datasets/WaefreBeorn/wubu3d-media/resolve/main/stills/storyboard_nine_lines.png
curl -L -O https://huggingface.co/datasets/WaefreBeorn/wubu3d-media/resolve/main/stills/storyboard_nine_lines.png.md
```

## What is deliberately *not* there

Third-party reference videos are **not redistributed**. `reference_studies/*_context_sheet.png` are our own sampled
frames, and each sidecar records the source post id so anyone can go back to the original. Contact sheets are one frame
per 2 s — evidence about pacing, staging and caption style, not a copy of someone else's film.

## Adding media

1. Put the file in the dataset under `stills/`, `reference_studies/` or `renders/`.
2. Write the `.md` sidecar first — frame numbers, what it shows, what it proves. No sidecar, no upload.
3. Keep it small: stills and sheets, never a full-length capture; a 15 MB video becomes three PNGs.
