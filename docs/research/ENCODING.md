# ENCODING.md — vertical short-film delivery specs (YouTube Shorts + TikTok)

Scope: CPU-rasterised vertical films, native renders 540×960 and 720×1280, 30 fps, assembled audio.
Deliverables go to YouTube Shorts and TikTok. Every number below carries its source URL; every
derived number is marked **computed** with the arithmetic shown.

Status: authoritative platform numbers quoted verbatim from Google/TikTok-owned pages, retrieved
2026-12-02. Where a platform publishes nothing, this document says so instead of inventing a figure.

---

## 0. TL;DR

| Decision | Value |
|---|---|
| Delivery resolution | **1080×1920** (upscale from native 540×960 / 720×1280) |
| fps | **30, constant (CFR)** |
| Codec / profile | **H.264 High profile**, level 4.2 (1080p) / 5.1 (2160p) |
| Pixel format | **yuv420p, 8-bit, BT.709, limited range** |
| Rate control | **CRF 18 capped** (`-maxrate 12M -bufsize 24M` at 1080p) |
| GOP | **60 frames = 2 s**, closed (`-sc_threshold 0`) |
| Audio | **AAC-LC, 48 kHz, stereo, 384 kbps** |
| Container | **MP4, `+faststart`**, no edit lists |
| Budget per finished minute | **62.88 MB/min** at 1080×1920 (video 8 Mbps + audio 384 kbps) |
| 25 GB shard | **397 one-minute films** (1,590 × 15 s, 795 × 30 s, 132 × 180 s) |

---

## 1. YouTube's official recommended upload encoding settings

Source: **https://support.google.com/youtube/answer/1722171?hl=en** ("YouTube recommended upload
encoding settings"). Quoted verbatim:

> **Container: MP4**
> - No Edit Lists (or the video might not get processed correctly)
> - moov atom at the front of the file (Fast Start)

> **Audio codec: AAC-LC or Opus or Eclipsa Audio**
> - Channels: Stereo or Stereo + 5.1 or Stereo + Eclipsa Audio
> - Sample rate: 48kHz

> **Video codec: H.264**
> - Progressive scan (no interlacing)
> - High Profile
> - 2 consecutive B frames
> - Closed GOP. GOP of half the frame rate.
> - CABAC
> - Variable bitrate. No bitrate limit is required, though we offer recommended bit rates below for reference
> - Chroma subsampling: 4:2:0

> **Frame rate**
> Content should be encoded and uploaded in the same frame rate it was recorded.
> Common frame rates include: 24, 25, 30, 48, 50, 60 frames per second (other frame rates are also acceptable).

Recommended video bitrates for SDR uploads (same page, verbatim table):

| Type | Standard frame rate (24, 25, 30) | High frame rate (48, 50, 60) |
|---|---|---|
| 8K | 80 – 160 Mbps | 120 – 240 Mbps |
| 2160p (4K) | **35–45 Mbps** | 53–68 Mbps |
| 1440p (2K) | 16 Mbps | 24 Mbps |
| 1080p | **8 Mbps** | 12 Mbps |
| 720p | 5 Mbps | 7.5 Mbps |
| 480p | 2.5 Mbps | 4 Mbps |
| 360p | 1 Mbps | 1.5 Mbps |

Recommended audio bitrates (same page, verbatim): **Mono 128 kbps, Stereo 384 kbps, 5.1 512 kbps.**

Colour (same page, verbatim):

> YouTube recommends BT.709 as the standard color space for SDR uploads

| Color Space | TRC | Primaries | Matrix |
|---|---|---|---|
| BT.709 | BT.709 (H.273 value: 1) | BT.709 (H.273 value 1) | BT.709 (H.273 value 1) |

> **Warning:** YouTube does not recommend the RGB color matrix on uploads. […] YouTube converts full color range to limited color range.

**Mapping the 16:9 table onto 9:16.** The table is indexed by resolution tier, not orientation.
**Computed:** 1080 × 1920 = 2,073,600 px = 1920 × 1080 = 2,073,600 px, so the *1080p* row applies
exactly to a 1080×1920 frame. **Computed:** 2160 × 3840 = 8,294,400 px = 4 × 2,073,600 px, exactly
the 2160p tier, so the *2160p* row (35–45 Mbps) applies to 2160×3840.

---

## 2. YouTube Shorts specifics

### 2.1 Length: 3 minutes, and what changed

Source: **https://support.google.com/youtube/answer/15424877?hl=en** ("Understand three-minute YouTube Shorts"):

> You can now create YouTube Shorts up to three minutes in length.

> **Videos uploaded after October 15, 2024:** Any videos uploaded on or after this date with a square or vertical aspect ratio up to three minutes in length will be categorized as Shorts on YouTube.

> **Videos uploaded after December 8, 2025:** [Official Artist Channels] Any videos uploaded on or after this date with a square or vertical aspect ratio up to three minutes in length will be categorized as Shorts on YouTube.

Announcement source: **https://blog.youtube/news-and-events/tall-updates-coming-to-shorts/** (3 Oct 2024):

> Starting on October 15, you can upload Shorts up to 3 minutes long. […] This change applies to videos that are square or taller in aspect ratio, and won't affect any videos you uploaded before October 15.

History, precisely:
- **Pre-Oct 2024:** 60 s cap (all Shorts). Superseded — see quote above.
- **15 Oct 2024:** 3-minute cap for square-or-taller uploads, standard channels.
- **8 Dec 2025:** same 3-minute rule extended to Official Artist Channels (source above).
- **Net today (Dec 2026):** 180 s is the hard ceiling for Shorts classification. 181 s is not a Short.

### 2.2 Aspect and resolution

Source: **https://support.google.com/youtube/answer/12779649?hl=en** ("Upload YouTube Shorts"):

> Select a short-video file:
> - Up to 3 minutes.
> - With a square or vertical aspect ratio.

Source: **https://support.google.com/youtube/answer/10059070?hl=en**:

> **Note:** You can upload Short videos with a maximum resolution of 1080p.

Important nuance: that 1080p cap is stated on the **in-app** creation flow. The Shorts *categorisation*
rule (15424877) is defined only by aspect ratio + duration, with no resolution ceiling. So a
2160×3840 vertical file ≤ 180 s uploaded through **Studio** still classifies as a Short; a 4K upload
through the phone app does not get the 4K treatment.

### 2.3 Re-encoding: yes, always. Bitrate: not published.

Source: **https://support.google.com/youtube/answer/4603579?hl=en**:

> Note that YouTube always re-encodes videos to optimize their playback quality.

That is the only official statement on the subject. **YouTube publishes no playback/rendition bitrate
for Shorts or for VOD in general.** Anyone quoting "Shorts plays at X Mbps" is quoting a third-party
measurement, not Google. The consequence for us is the one that matters: the upload is a *mezzanine*,
not the deliverable, so bitrate above the recommended envelope buys nothing — it is discarded at
transcode time. Encode to the recommended envelope and stop.

Same page, on framing and frame rate (relevant to §6):

> **Aspect ratio:** Videos should be in their native aspect ratios, and uploaded videos should never include letterboxing or pillarboxing bars.

> **Framerate:** Videos should be in their native frame rates without resampling.

Upload ceiling (for completeness): **https://support.google.com/youtube/answer/71673?hl=en**

> The maximum file size you can upload is 256 GB or 12 hours, whichever is less.

---

## 3. TikTok upload specs

TikTok does **not** publish an organic-upload encoding spec (no bitrate ceiling, no audio bitrate).
The authoritative TikTok-owned numbers come from two places: the ad-delivery spec (which is the same
ingest pipeline and is the strictest published envelope) and the Content Posting API.

Source: **https://ads.tiktok.com/help/article/tiktok-auction-in-feed-ads?lang=en** (TikTok Ads Help,
"Last updated: June 2026"), verbatim:

> - **Vertical (recommended)**: 9:16, more than or equal to 540\*960px.
> - **File formats**: .mp4, .mov, .mpeg, .3gp .avi.
> - **Video duration**: up to 10 minutes.
> - **File size**: Less than or equal to 500 MB.
> - **Bitrate**: More than or equal to 516 kbps.

Source: **https://developers.tiktok.com/docs/en/content-posting-api-media-transfer-guide** (last
updated 26 Nov 2026), verbatim:

> Each chunk must be at least 5 MB but no greater than 64 MB, except for the final chunk, which can be greater than chunk_size (up to 128 MB) […]

> There must be a minimum of 1 chunk and a maximum of 1000 chunks.

Source: **https://developers.tiktok.com/docs/en/content-posting-api-reference-direct-post**, accepted
upload MIME types, verbatim:

> video/mp4  video/quicktime  video/webm

Reading these together:

| Property | Value | Status |
|---|---|---|
| Resolution | 1080×1920 (9:16); platform floor 540×960 | official floor (ads spec) |
| Aspect | 9:16 | official |
| fps | 30 (TikTok publishes no fps requirement; 23–60 all ingest) | **not specified by TikTok** |
| Bitrate ceiling | **no published ceiling**; only a floor of 516 kbps | official floor only |
| Audio codec | **not specified**; AAC-LC in MP4 is the interoperable choice (`video/mp4` accepted) | inferred from accepted MIME types |
| Audio bitrate | **not specified by TikTok** | — |
| Max file size | 500 MB (ads spec); API chunking scales to ~1000 × 64 MB | official |
| Max duration | 10 min (ads spec); Shorts-relevant uploads are ≤180 s anyway | official |
| Container | MP4 | official |

**Practical read:** the 500 MB / 516 kbps numbers are an ad-delivery envelope, not a creator limit,
but they are the only TikTok-published ones and our 1080p masters sit far inside them: a 180 s film at
8 Mbps is **188.64 MB** (§4), i.e. 38 % of the 500 MB figure. **Computed:** 188.64 / 500 = 0.377.

---

## 4. Size table — worked arithmetic

Formula used everywhere: **MB = (video_kbps + audio_kbps) × seconds / 8 / 1000** (decimal MB,
1 MB = 1,000,000 bytes). This is a *ceiling* for capacity planning: it assumes the encoder actually
spends its target bitrate, which CRF-18 on flat cel/shader content typically does not.

Inputs, each from a source above:
- 1080×1920 video: **8,000 kbps** — YouTube SDR 1080p, standard frame rate (1722171).
- 2160×3840 video: **40,000 kbps** — midpoint of YouTube's 35–45 Mbps 2160p range (1722171).
  **Computed:** (35,000 + 45,000) / 2 = 40,000 kbps.
- Audio: **384 kbps** stereo AAC-LC (1722171).

### 4.1 1080×1920 @ 30 fps

Total stream rate **Computed:** 8,000 + 384 = **8,384 kbps**.

| Duration | Video kbps | Audio kbps | Arithmetic | **Size** |
|---|---|---|---|---|
| 15 s | 8,000 | 384 | 8,384 × 15 / 8 = 15,720 kB | **15.72 MB** |
| 30 s | 8,000 | 384 | 8,384 × 30 / 8 = 31,440 kB | **31.44 MB** |
| 60 s | 8,000 | 384 | 8,384 × 60 / 8 = 62,880 kB | **62.88 MB** |
| 180 s | 8,000 | 384 | 8,384 × 180 / 8 = 188,640 kB | **188.64 MB** |

### 4.2 2160×3840 @ 30 fps

Total stream rate **Computed:** 40,000 + 384 = **40,384 kbps**.

| Duration | Video kbps | Audio kbps | Arithmetic | **Size** |
|---|---|---|---|---|
| 15 s | 40,000 | 384 | 40,384 × 15 / 8 = 75,720 kB | **75.72 MB** |
| 30 s | 40,000 | 384 | 40,384 × 30 / 8 = 151,440 kB | **151.44 MB** |
| 60 s | 40,000 | 384 | 40,384 × 60 / 8 = 302,880 kB | **302.88 MB** |
| 180 s | 40,000 | 384 | 40,384 × 180 / 8 = 908,640 kB | **908.64 MB** |

Container overhead (moov, SPS/PPS, edit-free index) is under 0.5 % at these sizes and is ignored.
Real files land 1–3 % under these figures because CRF undershoots on flat regions; budget with the
table, not with the mean.

**Zero-cost trim if the shard gets tight:** drop audio to 256 kbps → 8,256 kbps at 1080p
(**Computed:** 8,256 × 60 / 8 / 1000 = 61.92 MB/min, a 1.5 % saving). Not worth the risk; 384 kbps is
what YouTube asks for and music-heavy shorts are exactly where AAC artifacts are audible.

---

## 5. The encode recipe

### 5.1 Encoder: libx264

**Choice: `libx264`.** Reasons, in order of weight:

1. YouTube's recommended video codec is H.264 and the recommended profile is High —
   https://support.google.com/youtube/answer/1722171. Encoding to the recommended format means the
   platform's first-generation transcode starts from the format it was tuned for.
2. **libx265 buys nothing on delivery.** Both platforms re-encode everything
   (https://support.google.com/youtube/answer/4603579: "YouTube always re-encodes videos"). The
   mezzanine's compression efficiency is discarded; only its fidelity survives. x265 at equal quality
   would cut *storage*, but at 2–4× encode time on a 4-core CPU raster farm, and with HEVC-in-MP4
   decode risk on older Android devices for TikTok (accepted MIME types are container-level only —
   https://developers.tiktok.com/docs/en/content-posting-api-reference-direct-post).
3. **Hardware NVENC: drafts only.** It is 5–10× faster but needs roughly 1.5–2× the bitrate for the
   same quality at a given CRF-equivalent, which is the opposite of what a 25 GB shard wants. Use it
   for review renders, never for the master.

### 5.2 Rate control: CRF 18, capped

**Choice: `-crf 18 -maxrate 12M -bufsize 24M`** (1080p); `-crf 20 -maxrate 45M -bufsize 90M` (2160p).

- CRF, not two-pass ABR, because two-pass optimises for a *file size target* and we do not have one —
  we have a *quality floor*. Two-pass on animation also wastes bits on static holds.
- CRF 18 at 8-bit 4:2:0 is the conventional "visually lossless" point for a mezzanine; below ~16 you
  are storing noise that the platform transcode deletes anyway.
- The `-maxrate` cap converts CRF into *capped CRF*: quality-targeted normally, hard ceiling on
  grain/shader-heavy shots so one shot cannot blow the shard budget. 12 Mbps = 1.5 × YouTube's 8 Mbps
  1080p recommendation (1722171) — room for the hard frames, still inside what the platform expects.
- **Two-pass is still the right tool in exactly one case:** when a film must fit a byte budget
  (e.g. an export that has to land under 500 MB for TikTok with 4K). Then `-b:v` + `-pass 1/2`.

### 5.3 GOP and B-frames

`-g 60 -keyint_min 60 -sc_threshold 0` = a keyframe every 2 s, closed GOP.
`-x264-params "bframes=2:cabac=1:ref=3"` = 2 consecutive B-frames, CABAC.

- 2 B-frames and CABAC are verbatim requirements from 1722171.
- 2 s keyframes come from YouTube's encoder guidance, **https://support.google.com/youtube/answer/2853702**:
  > Keyframe frequency: **Recommended 2 seconds** / **Do not exceed 4 seconds**
- Note the honest conflict: 1722171 says "Closed GOP. GOP of half the frame rate." — at 30 fps that is
  `-g 15` (0.5 s). We deliberately use 2 s because 0.5 s keyframes cost roughly 5–10 % bitrate on
  animation for a seek granularity nobody uses on a 60 s vertical. Both are accepted; 2 s is the
  documented live recommendation and is what the platform's own guidance calls "recommended".
- `-sc_threshold 0` forces strictly periodic keyframes so the GOP is *closed and predictable*, which is
  what "closed GOP" asks for and what keeps segment boundaries clean if these are ever HLS-packaged.

### 5.4 Pixel format and colour

`-pix_fmt yuv420p -color_primaries bt709 -color_trc bt709 -colorspace bt709 -color_range tv`

- 4:2:0 is the verbatim recommendation (1722171). 4:2:2/4:4:4 gains nothing: the platform converts.
- 8-bit SDR. 10-bit SDR is converted down anyway and only inflates the mezzanine.
- BT.709 tags on all three axes because untagged uploads force YouTube to guess:
  > The upload color space has unknown or unspecified color matrix and primaries. → Assumes BT.709 color matrix and primaries.
  Guessing usually lands correctly, but "usually" is how you get a subtly green short.
- `-color_range tv` because "YouTube converts full color range to limited color range" (1722171) —
  tagging it correctly up front avoids a second conversion.
- Never tag RGB: "YouTube does not recommend the RGB color matrix on uploads" (1722171). Our
  rasteriser works in RGB; the `format=yuv420p` filter is the conversion point, done once, in ffmpeg.

### 5.5 Faststart and edit lists

`-movflags +faststart` — 1722171 requires "moov atom at the front of the file (Fast Start)", and warns
"No Edit Lists (or the video might not get processed correctly)". ffmpeg writes no edit lists for a
simple CFR stream; do not add `-use_editlist 0` to a plain MP4 (it is an MP4 *demuxer/muxer* option for
fragmented or trimmed streams, and is unnecessary here).

### 5.6 Audio

`-c:a aac -b:a 384k -ar 48000 -ac 2`

- 48 kHz and stereo 384 kbps are verbatim from 1722171. AAC-LC is the first-listed codec there.
- Resample once, at encode, from whatever the synth produced — never let the platform resample.
- Normalise to about **−14 LUFS integrated** with a **−1 dBTP** ceiling before this step (loudness
  normalisation is the platform's job to *undo*, not ours to fight; a hot mix just gets turned down
  and loses the transient impact you mixed for). This is engineering practice, not a platform spec —
  neither YouTube nor TikTok publishes a required LUFS for uploads.

### 5.7 Scaling

`scale=1080:1920:flags=lanczos,setsar=1`

Our sources are 540×960 and 720×1280. **Computed:** 1080 / 540 = 2.0× and 1080 / 720 = 1.5×. Upscaling
adds no detail — it exists to (a) stop YouTube classifying the upload in the 540p/720p tier and
serving a 540p rendition, and (b) keep one delivery pipeline instead of two. `setsar=1` prevents a
non-square SAR that some players honour and others ignore.

### 5.8 Command line (verified on ffmpeg n9.0.1)

```bash
ffmpeg -y -i master.mov \
  -vf "scale=1080:1920:flags=lanczos,setsar=1,format=yuv420p" \
  -c:v libx264 -profile:v high -level:v 4.2 -preset slow -crf 18 \
  -maxrate 12M -bufsize 24M \
  -g 60 -keyint_min 60 -sc_threshold 0 \
  -x264-params "bframes=2:cabac=1:ref=3" \
  -color_primaries bt709 -color_trc bt709 -colorspace bt709 -color_range tv \
  -r 30 -fps_mode cfr \
  -c:a aac -b:a 384k -ar 48000 -ac 2 \
  -movflags +faststart \
  out_1080x1920.mp4
```

4K variant: `scale=2160:3840`, `-level:v 5.1`, `-crf 20 -maxrate 45M -bufsize 90M`, everything else
identical.

**Verification actually run** (2026-12-02, ffmpeg n9.0.1, 4-core container): the command above was
executed on a synthetic 720×1280 source. `ffprobe` on the output confirmed
`codec_name=h264 profile=High 1080x1920 pix_fmt=yuv420p color_range=tv color_space=bt709
r_frame_rate=30/1`, `moov` at byte offset 36 (i.e. before `mdat`, faststart working), and exactly two
keyframes in 120 frames (2 s GOP). The 4K variant with `-level:v 5.1` also encoded clean. Note the
synthetic `testsrc2` pattern is worst-case noise: it hit 7.59 Mbps at CRF 18, comfortably under the
12 Mbps cap, which is the behaviour the cap is there to guarantee.

---

## 6. What not to do

| # | Don't | Why / what happens | Source |
|---|---|---|---|
| 1 | Upload 181 s or longer and expect a Short | ≤ 3 min **and** square-or-vertical is the entire classification rule; over it, it becomes a long-form video | https://support.google.com/youtube/answer/15424877 · https://support.google.com/youtube/answer/12779649 |
| 2 | Upload 16:9 with pillarbox bars "to make it fit" | "uploaded videos should never include letterboxing or pillarboxing bars"; and a 16:9 file is not square-or-vertical, so it is not a Short | https://support.google.com/youtube/answer/4603579 · https://support.google.com/youtube/answer/12779649 |
| 3 | Use a commercial track in a 61–180 s Short | "Any Short that is over one minute in duration with an active copyright claim of any type […] will be blocked globally on YouTube" — not muted, *blocked* | https://support.google.com/youtube/answer/15424877 |
| 4 | Deliver VFR (or a 29.97/30 mix from a shader clock) | "should be encoded and uploaded in the same frame rate it was recorded"; resampling causes judder, and VFR breaks the keyframe cadence and can desync audio | https://support.google.com/youtube/answer/1722171 · https://support.google.com/youtube/answer/4603579 |
| 5 | Interlaced output | "Progressive scan (no interlacing)"; 1080i is deinterlaced to 1080p30 before upload, halving your vertical detail | https://support.google.com/youtube/answer/1722171 |
| 6 | 4:2:2 / 4:4:4 / 10-bit / RGB-tagged files | Recommendation is 4:2:0, 8-bit SDR, BT.709; RGB matrix is explicitly not recommended and full range is converted to limited — every mismatch is a conversion you don't control | https://support.google.com/youtube/answer/1722171 |
| 7 | Leave colour tags unset | YouTube assumes BT.709 but may re-tag primaries/matrix per its standardisation table; untagged is a guess, not a setting | https://support.google.com/youtube/answer/1722171 |
| 8 | Ship a 4K file through the phone app | "maximum resolution of 1080p" for in-app Shorts uploads — the 4K is silently discarded | https://support.google.com/youtube/answer/10059070 |
| 9 | Chase bitrate above the recommended envelope | "YouTube always re-encodes"; nothing above the envelope survives, you only pay storage and upload time | https://support.google.com/youtube/answer/4603579 |
| 10 | Push TikTok files past 500 MB | 500 MB is the published ingest ceiling; the API only rescues you via chunking (5–64 MB chunks, ≤1000 chunks) | https://ads.tiktok.com/help/article/tiktok-auction-in-feed-ads?lang=en · https://developers.tiktok.com/docs/en/content-posting-api-media-transfer-guide |
| 11 | Put the moov atom at the end (default for some muxers) | "moov atom at the front of the file (Fast Start)" — otherwise processing starts late or stalls | https://support.google.com/youtube/answer/1722171 |
| 12 | Edit lists / trimmed-stream metadata | "No Edit Lists (or the video might not get processed correctly)" | https://support.google.com/youtube/answer/1722171 |
| 13 | Upload > 256 GB or > 12 h | Hard rejection at the door | https://support.google.com/youtube/answer/71673 |

Two failure modes worth naming even though neither platform documents them, because they bite
CPU-rasterised content specifically: **(a)** dithering the 8-bit output with an ordered pattern that
beats against the platform's own dither at transcode → visible crawling in flat gradients; keep
gradients wide and rely on grain, not on 1-LSB dither. **(b)** encoding a 540×960 native master and
letting the upscale happen at upload — you lose control of the scaler and get a 540p rendition.
Both are rationale, not sourced policy.

---

## 7. Storage policy for the 25 GB shard

Headline numbers:

| Delivery tier | Video | Audio | **MB per finished minute** | Arithmetic |
|---|---|---|---|---|
| 1080×1920 | 8,000 kbps | 384 kbps | **62.88 MB/min** | 8,384 × 60 / 8 / 1000 |
| 2160×3840 | 40,000 kbps | 384 kbps | **302.88 MB/min** | 40,384 × 60 / 8 / 1000 |

Shard capacity, **computed** as `25,000 MB (decimal) / (per-minute rate × duration in min)`:

| Film length | MB each @1080p | **Films per 25 GB @1080p** | MB each @4K | Films per 25 GB @4K |
|---|---|---|---|---|
| 15 s | 15.72 | **1,590** | 75.72 | 330 |
| 30 s | 31.44 | **795** | 151.44 | 165 |
| 60 s | 62.88 | **397** | 302.88 | 82 |
| 180 s | 188.64 | **132** | 908.64 | 27 |

Worked example for the 60 s row: **Computed:** 25,000 MB / 62.88 MB = 397.58 → **397 films**, with
0.58 × 62.88 = 36.5 MB left over — under one more film, so 397 is the honest number, not 398.
If the shard is provisioned as 25 GiB instead of 25 GB: **Computed:** 25,600 MiB / 62.88 = 407.1 →
**407 films**.

**Policy, stated plainly:**

1. **Store 1080×1920 as the delivery master. Keep 4K out of the hot shard.** At the same runtime a 4K
   master costs 4.82× the bytes (**Computed:** 302.88 / 62.88 = 4.82) and delivers nothing: YouTube
   serves Shorts at 1080p and the in-app path caps at 1080p anyway (§2.2). 4K is an archive format
   here, not a delivery format.
2. **Budget 63 MB per finished minute**, 397 films per 25 GB shard for one-minute cuts. That is the
   *ceiling*; expect real files at CRF 18 to land well under it on flat cel content, so treat 397 as
   conservative and re-measure after the first 20 films rather than trusting the model.
3. **Never fill past 90 %.** 25 GB × 0.9 = 22,500 MB → **Computed:** 22,500 / 62.88 = 357.8 → **357
   films** is the operational cap before the shard rolls over.
4. **Keep the mezzanine, delete the intermediates.** Native 540×960/720×1280 masters, PNG frame
   sequences and WAV stems are working files; only the encoded MP4 and the render config belong on
   the shard.

---

## 8. Source index

| ID | URL | Used for |
|---|---|---|
| S1 | https://support.google.com/youtube/answer/1722171?hl=en | container, codecs, profile, GOP, CABAC, 4:2:0, bitrate tables, 48 kHz/384 kbps, BT.709, faststart, no edit lists |
| S2 | https://support.google.com/youtube/answer/4603579?hl=en | "always re-encodes", native fps/no resampling, no letterboxing |
| S3 | https://support.google.com/youtube/answer/12779649?hl=en | Shorts upload: ≤3 min, square or vertical |
| S4 | https://support.google.com/youtube/answer/15424877?hl=en | 3-min Shorts, Oct 15 2024 / Dec 8 2025 dates, >1 min claim = global block |
| S5 | https://blog.youtube/news-and-events/tall-updates-coming-to-shorts/ | 15 Oct 2024 announcement |
| S6 | https://support.google.com/youtube/answer/10059070?hl=en | in-app 1080p cap, "up to 3 minutes" |
| S7 | https://support.google.com/youtube/answer/2853702?hl=en | keyframe 2 s recommended / 4 s max |
| S8 | https://support.google.com/youtube/answer/71673?hl=en | 256 GB / 12 h upload ceiling |
| S9 | https://ads.tiktok.com/help/article/tiktok-auction-in-feed-ads?lang=en | TikTok 9:16 ≥540×960, ≤500 MB, ≥516 kbps, ≤10 min, mp4/mov |
| S10 | https://developers.tiktok.com/docs/en/content-posting-api-media-transfer-guide | chunk sizes, ≤1000 chunks |
| S11 | https://developers.tiktok.com/docs/en/content-posting-api-reference-direct-post | accepted MIME types (mp4/quicktime/webm) |


---

## Measured on our own film, because the table above is arithmetic and arithmetic is not an encoder

The table assumes a fixed bitrate. Our content is flat-shaded blocky geometry with a caption plate — almost no
high-frequency detail — so CRF lands far below the 8 Mbps the table budgets. Measured on the shipped film4
(`/tmp/film4_ship.mp4`, 30.5 s, 915 frames, 540x960 native, real audio at −19.5 dB):

| export | settings | file | MB | MB per minute |
|---|---|---|---|---|
| 1080x1920 | libx264 high 4.2, CRF 18, maxrate 12M, gop 60, AAC 384k | `/tmp/f4_1080.mp4` | **12.5** | **24.6** |
| 540x960 native | libx264 CRF 20, AAC 192k | `/tmp/f4_native.mp4` | **3.1** | **6.1** |

Both encodes took 25 s wall for a 30.5 s film on this box (1.2 s of encode per second of film).

So the storage policy in practice: **24.6 MB per finished minute at 1080x1920**, 6.1 MB at native 540x960. A 25 GB
shard at the 90% operational cap holds **~915 one-minute films at 1080p**, or ~3,700 at native resolution — the
arithmetic table's 357 was budgeting bitrate we never spend. Upload the 1080x1920 CRF 18 master given above; keep
the native 540x960 as the cheap archive copy, since it is a fifth of the size and re-encodes to nothing better.
