# Cartoon sauce corpus — every link sent, categorized (2026-12-11)

Harvest: all `messages` in the session store (`/opt/data/state.db`), user role, URL regex.
2,057 raw → 1,928 cleaned distinct (token/API junk removed). Distinct X posts 236, GitHub
repos 178, web references ~1,191. Cross-reference vs `docs/GAPS.md` (133 post ids filed):
**97 posts were never filed. 52 of them now return 404** (deleted; mostly @stellan628605 —
that account's lane corpus is unrecoverable except where GAPS.md already recorded it).
42 fetched live via `api.fxtwitter.com`; only 4 carry video. This doc is the index; the
directing rules extracted from it now live in the `animated-short-film` skill reference
`references/lane-corpus-2026-12-11.md` (coverage grammar, acting constants, contact QA).

## Why this exists

"Filing" a reference (GAPS.md intake) was treated as learning it. It was not: the filed
films were never converted into directing rules, so twobit shipped as 18 shots of one
eye-level wide two-shot with actors sliced at the frame edges on shots 4, 5, 13 and 14 —
defects every visibility gate passed because the predicates test centre lines, not body
width. The fix is twofold: rules in the skills (done), and this corpus kept as the source
list so the next pass starts from evidence, not memory.

## Perceived this pass

- **kurari234** (missed filing; 576x1024, 58.7s vertical): coverage variety is the craft —
  establishing wide, eye-level MCU, overhead dinner table, low sword-raise, OTS pair,
  stool-prop insert, aftermath. Hero face static throughout; blocking (alone/followed/
  back-turned/separated/over fallen props) carries all emotion. Nouns pictured literally
  (dinner→table, STOP→sign, award→ribbons). Captions placed on subjects.
- **NodeAILive cloth skirt / mcnabbd cloth compression demos**: solver tech refs, not directing.
- **@rblxanimates production skill** (GitHub `Harishisonline/rblx-animates-skill`, fetched
  whole): ACTING pose-hit constants, CLEAN_ANIMATION contact QA (FLOAT 0.15u / NOTOUCH
  0.35u / EYELINE 35°), craftee cut sequence, LOOK/ENDING/VIRAL references. Our skills now
  carry these numbers with attribution in-file.

## Fetched pages that changed skill text

- canmom.art/animation/smears — smear doctrine (brief distortion along motion; blur = exposure).
- learn.toonboom.com squash-and-stretch — volume conservation (already in skill, confirmed).
- bloxdevguides In-This-Town guide — premise test (≤10 words / one shot / ≥5 gags), comment hook.
- bloxdevguides narrator-voice — 1.1x speed, 0.15s line gaps, locked voice per character.
- fiveable blocking + camera-movement notes — height-as-meaning corroboration.

## Twobit fixes shipped with this pass (all frame-verified by eye)

| shot | defect | fix |
|---|---|---|
| 4 | both leads sliced at edges | size 0.44→0.32 |
| 5 | outer shoulders/arms sliced | size 0.40→0.32 |
| 13 | both faces sliced (head-turn beat) | size 1.30→0.85→0.68→0.58 |
| 14 | nearer man sliced (bus beat) | size 0.92→0.58, b.x 2.27→1.95 (separation was the lever; `pan` is not a filmc key — silently dropped) |
| 12 | turn beat opened on the same wide (beat 6) | converted to MCU single on A (`frame:"head"`, headfill 0.6) — master→single→reaction-single sequence now: 11 wide → 12 MCU A → 13 MCU B → 14 bus wide |
| 16 | payoff "He stayed" played wide (beat 8) | converted to MCU single on B (`frame:"head"`, `head_b:1`, headfill 0.55) — payoff lands on the staying man's face (frame 587 "kerb", verified) |
| 9 | beat 5 opened wide | converted to MCU single on B (`frame:"head"`, `head_b:1`) — beat 5 now cuts B-single (f408 "louder") → A-single (pre-existing shot-10 head CU) |
| 4 | authored motive "me talking" played wide | MCU single on A (headfill 0.5), f185 "late" verified |
| 7 | authored motive "his head" played wide | MCU single on B (head_b, headfill 0.55), f300 "said" verified |
| 8 | authored motive "me close" played wide | MCU single on A (headfill 0.5), f365 "again" verified — 10 of 18 shots are now singles; wides remain only on establishing/travel/both/bus/departure |

| 3 | authored motive "my face" but played as a wide | converted to MCU single on A (`frame:"head"`, headfill 0.5 — 0.6 cropped the left eye) |
| 5 | authored motive "him listening" played wide | converted to MCU single on B (`head_b:1`, headfill 0.55), f225 verified |

| 15 | right man sliced at frame edge in the approved regress frames (size 0.5, pair 2.3 m apart) | size 0.5→0.32; frame 558 verified both men fully inside with margin |
| — (sound, gaps) | inter-beat silences ran 0.06-2.14s (5.4s of 23.1s = dead air; one 2.14s mid-film hole) | every inter-beat gap normalized to 0.20s (sample-exact cut/insert at word boundaries, words retimed); runtime 23.12s->19.57s; regress re-blessed (frames eyeballed intact, bump re-verified at f700). Lane spec: short breaths between lines, pace over dead air |

| — (sound) | narration at 1.0x with zero inter-word gaps | voice sped 1.12x (atempo, pitch preserved), words/seconds rescaled; total 25.90s→23.12s. Lane spec (VOICE_SPEC in the rblx skill): ~1.1x pace, short gaps. Regress baseline re-blessed for this + shot 15 (dHash 3-4/64 pre-bless, frames eyeballed) |

| 11 | travel wide (size 0.8) sliced BOTH men at the edges mid-shot, autofix on or off | size 0.34; f310 "louder" verified both fully inside |
| singles (all) | full-film sheet at shipped settings: heads crowded/cropping frame edges in every MCU (hair at edges at 540x960 autofix-on) | A headfill 0.32 / B 0.40 (probed via WU_HEAD_FILL: 0.30 clears A, 0.40 clears B); turn end yaw1 126->100 so the held end-state is rear-3/4 with a face sliver, not the back of the head; A's slight head roll is pose acting (torso/background level), kept |
| singles (all) | fill tweaks alone couldn't clear hair crops (A left / B right at f155/f165) — the solve aimed 0.16M in FRONT of the head centre (half a portrait half-frame off-axis) and assumed a 0.40m skull vs the ~0.52m head+hair block | engine fix in toon_camera head solve (live copy only): aim offset 0.16->0.03, skull 0.40->0.52; verified f155/f165/f450 hair clear on all edges, still MCU; regress sheet wide unaffected |
| (smear check) | researched smear grammar (elongated inbetween 1-2f, stretch along path); measured bus peak travel ~0.4m/frame on 10.5m body = 4% | REJECTED for bus (true smear invisible at 4%; stylised stretch reads rubber on vehicles); actor fast moves already smear via 0.12s pose crossfade + head spring; applicability rule recorded in skill reference |
| (dialogue life) | researched anticipation (4f preparatory reverse move, ACTING.md lane spec + 12-principles sources); found twobit never set `talker`, so envA/envB were permanently 0 and every env-driven pose term (P_TALK bob/arm/head pitch) was DEAD — only the viseme mouth moved; head spring (2.2Hz) additionally filters syllable-rate terms to ~1px | wired a lead envelope (same caption-gated source as env, t+4f) through camera gating -> stage -> pose; anticipation pull-back applied BOTH as primary (spring-lagged secondary) and POST-spring (speech hits must not be spring-filtered); set talker=1 on all twobit shots (A narrates; viseme talk-pick already defaulted to A); verified anticA peaks 1.0/0.803 at syllable rises (WU_ENV_DEBUG), mouth open/closed/open across strip; regress re-blessed dhash 0/64 f558 eyeballed intact; size_gate held by blank-line compaction (toon_camera.c 604->600) |
| 7 (insert) | no shot in the film proved a story fact the wide couldn't (lane grammar: every story object gets an insert) | curb/feet insert prepended to beat 7 (`insert:curb`, look at B's feet, insert_h 0.55, size 0.52, eye_y 1.05 -- low eye + finite floor quad showed a void strip until the eye rose); "he" lands on planted shoes, verified f422 |
| idle (all) | breathing was a symmetric sine at the same phase for both20 actors (synchronised = mechanical; researched additive-idle practice: asymmetric inhale/hold/exhale/pause, ~3.4s cycle, per-character phase offset) | `cast_breath01`/`cast_breath_phase` in film_cast_pose (deterministic per-cast phase from scale+rest centroid -- det_gate-safe), wired into cast_pose_idle (arm swing phase + high-joint breath pitch) and toon_actor_pose (sway/breathe); regress re-blessed dhash 3-4/64, f558 eyeballed |
| (sound + script rewrite, WUBUMV) | USER: "sound is wrong" + "script makes no sense, pull from new wubumv". SOUND ROOT CAUSE: the twobit binary only ever wrote SYNTHESISED CUE tones (film_cues_to_wav) -- delivered mp4s muxed cue blips/silence as the soundtrack (transcribes to EMPTY); and vo/twobit_voice.wav itself was corrupt (constant full-scale broadband from sample-level gap editing; partial garbage transcript). FIX: rebuilt voice from scratch (Piper lessac TTS per line, silence-trim, 0.30s gaps, peak-norm) and mux REAL voice over rendered video. SCRIPT REBUFFED per WUBUMV cannon (pulled 2026-12, WUBU3D_ANIMATION_CANNON + REBUFFED_STORIES laws: law sentence 1, price in one line, visible score, ending re-reads): was atmosphere/pronoun soup ("He stayed... He was there again" -- which he?); now law="Nobody talks at the last stop. The bus takes whoever talks when it comes." price="Talking is how you get taken." score=A's open mouth vs B's shut mouth in every MCU + the inch turn; ending loop re-read ("I am still talking. He is still waiting." -- taken talker talks forever INSIDE the bus, waiter waits forever). 9 lines x 4-8 words (filmc checks), 62 words, 18.50s. Regress slice moved 556-561 -> 548-553 (film now 555 frames), re-blessed eyeballed f550 intact. Delivered mp4 audio transcribes clean end-to-end. OPEN: renderer still cannot mux voice itself (cue wav only) -- delivery muxes voice in ffmpeg; engine-side voice track is future work |
| (speech sync + flap hunt) | USER: "they seizure and go blap blap, speech broken". Three root causes, all measured: (1) raw syllable-gated env drove jaw/arms/bob at 4.6Hz -> stateless envelope follower (toon_env.c env_smooth_at/jaw_smooth_at, attack/release over past samples, det-safe) + WU_ENVRAW kill-switch; (2) animated mouth box at z0.181 BEHIND face decal 0.184 (only overflow below decal edge showed, 9-13px slot) -> z0.190 + contrast-stretched jaw-led opening (measured 8->17px across phrase); (3) FILMC CLOCK: share-model beat layout + seconds_offsets double-counted word times (header vs voice up to 2.2s) and shot durs built on rescaled header clock -> filmc ASR clock (beats from words.txt when supplied; place_words_on_audio skipped; gap=0; seconds=18.953 real wav len; zero-duration whisper words repaired; JSON shot durs = voice beat spans). Header onsets now match voice EXACTLY (max offset 0.000), caption at t4.5 reads "was" as spoken, mouth opens mid-speech (vision). Shot3 pose P_POINT was gait-overridden by `to` delta -> P_TALK. Head/bob/anticipation gains raised ~2x (were subpixel). Regress re-blessed (dhash 21-30 = resync timing, f558 eyeballed intact) | gates: suite 655/0, regress PASS, size PASS, vis pending at doc time |
| (ots bake) | bake-time placeholder for frame:'ots' now computes the same axis eye from marks (film_c_shots) instead of cam_head-subject; live solve still overrides | regen: regress PASS exact (live path unchanged), tbl head=2; bin/filmc rebuilt (film_c_build.sh does not rebuild it — recorded trap) |
| 19 (walk-off) | shot19 yaw 35->90 (A faces walk direction; was sidestepping front-facing) + authored `to:[6.0,2.2]` — without `to`, last-shot bx==ax so gait speed sp=0 and A walked in place (treadmill tail 2.8s) | strip f500/545/563: A turns away, strides right exiting frame, feet planted no skating, B planted still; regress re-blessed (dhash 15-20/64 = A crossing frame, f558 eyeballed intact) |
| 8-9 (OTS pair 2) | beat4 singles -> ots pair mirroring beat2 (shot8 over B subj A with B yaw -101 facing A; shot9 over A subj B with A yaw 79, B yaw -60 so subject face turns into camera) | f267+f288 PASS (faces 100% clear, foreground right-edge anchored; f267 foreground ~40% — heavy but edge-anchored, accepted); suite 655/0, regress PASS |
| 4 (OTS reverse) | completed the shot/reverse pair: shot4 -> ots over B (subject A, B yaw -100 faces A); first attempt eye derived from B's yaw landed 0.73m off-axis (B out of frame — yaw lerp in flight) | REWROTE solve AXIS-based (eye on fg->subject axis, stepped back/side; yaw only aims the look point): f160 reverse OTS PASS (right-edge mass ~35%, A face clear), f180 pair-shot unchanged PASS; suite 655/0, regress PASS, size PASS |
| 5 (OTS built) | built `frame:'ots'` (head_frame=2): new behind-partner solve `toon_ots_eye` (toon_lens.h) — eye = foreground head - facing*0.70 + right*0.38, aimed at subject head centre; filmc parses "ots" (head_b names SUBJECT); twobit beat2 "him listening" is now a true OTS over A's shoulder (A yaw 77 faces B, no mark moves) | VERIFIED f180 shipped settings: connected right-edge foreground mass ~25-35%, B face fully clear, gaze into foreground; side sweep 0.45 floating / 0.36 connected-38% / default 0.38; shot4 A-single with new yaw clean (hair clear); suite 655/0, regress PASS, size_gate PASS (toon_camera blank-compacted), include_check PASS; process trap found+recorded: filmc_build.sh does NOT rebuild bin/filmc (make bin/filmc first after filmc source changes) |
| 5 (OTS attempt 2) | researched OTS occupancy (20-33% width, face protected); tuned THREE foreground spots with A yawed to face B, held through the single via next-shot marks | ALL fragmented/pinched (head lobe + neck strip + shoulder lobe, B's shoulder in the notch) though face always clear; root cause geometric: head-solve camera is front-of-subject, partner seen edge-on from back-quarter — true OTS needs a camera-behind-partner solve (`frame:'ots'`, future feature spec in skill); marks reverted, regress exact |
| 5 (OTS probe) | researched dirty-single/OTS grammar (foreground partner soft at edge, eyeline near lens, shot/reverse pairs) and tried A foreground in B's "him listening" single via marks | REJECTED frame-side: foreground too large/sharp, silhouettes merged, occluded subject; engine blocker = cast placement lerps mark->next-mark DURING the shot (no hold key), so a foreground can't be held through a single; marks reverted, regress exact; trap + future feature (placement-hold key) recorded in skill reference |
| 13 (turn) | a yaw change between two head shots is invisible (eye follows yaw); the cut version read static | `byaw1` plumbed end-to-end (film `b.yaw1` → bake → emit tail → `ToonShot.byaw1` → stage lerp on the lead's hold/smoothstep clock; eye stays locked to static `byaw`): ONE shot, frontal ("his") → turned away ("an") verified f348/f378 |
| — (script sync) | beats didn't contain the shots their lines describe: the inch-turn singles played under "The bus came", and caption/shot clocks diverged ~1.5s after the gap cuts | beats restructured so each narration line carries its shots (inch line: watcher MCU-A → B still → B turned, "an inch" verified on the turned single); shot durations scaled per-beat to the header caption boundaries extracted from TOON_WORD, so layout and captions share one clock; regress re-blessed (558 = final night wide "there", eyeballed intact) |

| 17 | departure played at the same eye level as everything else | high angle (`eye_y` 3.4): f645 clearly looking down, tops of heads visible, both men in frame. Shot 2 low-angle (`eye_y` 0.45) was REVERTED: at wide stand-off the pitch change doesn't read (trap: eye_y effect scales as 1/distance) |

| 18 | film ended on a plain wide, no hook | end-card bumper plumbed end-to-end in filmc (`"bump"`/`bump_t0`/`bump_dur` keys; renderer already drew it) — "HE STAYED" circular-vignette card over the final wide (f700, verified) |

Engine plumbing added for the above (2026-12-11): `head_b` end-to-end (film
types ShotPlan+Shot, JSON parser, emitter tail %d — was a literal 0; camera
solve in toon_camera.c already consumed it) and a dedicated `headfill`
document key, because `"fill"` is also the light-array key and the parser
reads it twice (j_num on an array returns the default 0.75, so an authored
scalar silently deletes the light fill). Two traps measured this pass:
the render-time shot boundaries come from voice-timed beats, NOT the JSON
durations (frame 497 is shot 13, not shot 12 — find spans with
WU_ACTOR_DEBUG camera distance, camafter's shot number is not the timeline);
and world +x appears on image LEFT when the camera looks down +z, so the
rust man (B) reads as the left man in wides — verify identity by shirt
pixels, never by assumed side.

Next build order (lane order, not yet done): shot 13 as single MCU on the turning man
(head_b device) instead of a pulled-back two-shot; OTS dirty single for the boarding beat;
prop insert for "He stayed"; additive idle on both men; pose-hit the head turn on the word.

| 6 (WUBUMV cannon rewrite) | new WUBUMV (f5c7b0f) pulled + read: ANIMATION_CANNON Parts I-III, REBUFFED_STORIES, AGGREGATE_LEARNING_SYNTHESIS sections 1-10/35-40/46-47. All prior twobit scripts scrapped per user order. New bible docs/research/twobit-story-cannon.md: white-line law ("Nobody crosses the white line before the bus" line 1, price line 2, payer price line 3 "Last winter it took the man beside me"), score = feet vs white curb line shown wide + insert CU, acted-dialogue engine, role-reversal ending (silent man crosses last to save talker; talker becomes the waiter). 9 lines, 64 words, 16.19s, Piper length_scale 0.82 (237 wpm), whisper-exact. Staging traps measured: two-shot B clamp (b.x=8 does NOT remove B — delete b key); set6 wide bake loses A mid-shot (eye drift vs gait) — beat9 cloned from proven beat8 set5 shot. Bump HE CROSSED replaces HE STAYED. |

| 7 (events-on-screen restage) | User rejected row 6's film: "the things you're writing about are not in the video... way too fast." Hostile 1fps sheet (captions ignored) proved: no white line anywhere (prop missing; road stripes off + wrong surface), no z-crossing ever (all marks z=2.2), boarding = B key deleted, 237wpm with 0.35-0.49s shots. Engine additions: (1) whiteline pavement prop end-to-end (unlit box; textured quad painted mustard via floor_tex -- measured), (2) B in-shot walk: JSON b.to -> ShotPlan.b_to -> Shot.bx2/bz2 -> toon_cast_place lerp + rq probe mirror + stage gait-rate/travel-facing/pose override (B was pinned static, gait hard-coded 0), (3) B not drawn at pose_b==0 (clamped ghost at frame edge, measured f700). Restage: 10 shots, z-crossings for both men, bus stopped at kerb door-side (bus_x 0.5), B crosses last to door, bus departs, A retakes B's spot; voice length_scale 1.30 + 0.45 gaps + 2.5s tail = 23.87s. All beats frame-verified 540x960; hostile sheet re-run on final encode before delivery. |
