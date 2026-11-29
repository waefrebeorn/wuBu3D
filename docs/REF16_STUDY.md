# Reference 16 — We Glitched The System (@Stellan628605)

| | |
|---|---|
| url | https://x.com/Stellan628605/status/2126976472384713071 |
| posted | 2026-11-29 09:48 UTC |
| canvas | 1080×1920 (analysed at 720×1280) |
| rate | 60 fps |
| length | 131.19 s · 7,869 frames |
| cuts | 73 (mean shot **1.80 s**) |
| engagement at probe | 25 likes, 1,332 views (fresh) |

## What it is

A city street called MAIN ST. Blocky Roblox avatars — a narrator kid in a white shirt with orange
curly hair, a girl in pink, an admin in a blue jacket, a black-clad player named **Destroyer**, a
**mailman**, a green-suited figure — living through a normal Tuesday until they walk off the sidewalk
and the world starts failing: a chain-link fence they glitch through, a system panel, a ban.

## The three devices worth stealing

1. **Name tags over every head.** A small dark plate with white type, pinned above the character, and
   carrying the character's *function*: `Destroyer`, `FlyHax_1337`, `ADMIN`, `mailman`. It reads as
   diegetic UI — the game telling you what a person is — and it costs nothing to draw.
2. **The system panel.** When the world breaks, a terminal plate appears in the world:
   `MAP: MAIN STREET / NPCS: 8 / SERVER'S STABLE`, later `banned`, `turned`. Green monospace on near
   black. This is the film's exposition engine: the rules of the world are shown, not explained.
3. **The glitch.** Characters sliding through solid geometry with a purple/black smear, plus a
   horizontal-row tear on the frame. Cheap, and it is the title.

## Language and rhythm

- **One or two words per caption**, white, centred, no band, changing 2–3× per sentence: `world`,
  `us`, `crash`, `they`, `names`. A sentence is spread across four or five shots.
- **A cut every 1.8 s**, and the cut lands on the word, not on a beat.
- **Extreme close-ups** of the face for the emotional beats ("help", "everything") — the head fills
  half the frame.
- **Inserts** of ordinary objects carry the narration: a lemonade stand's price card, a shadow on the
  pavement, a mailbox.
- **Day → blue hour** in the same street for the last act.
- Colour is saturated daylight: blue glass towers, yellow-and-white stand canopy, red car, and the
  cast costumed in high-chroma shirts so every figure separates from the concrete.

## What this box already has, and what it did not

Already: blocky cast, framed cameras, word-timed captions, hard cuts, a street-scale set is now
`WU_SET_CITY`.

Did not, and now does (built for this study):
- `draw_tag()` — a nametag plate over a head, projected from the head's world position (`tools/toon.c`);
- `draw_panel()` — the system plate, three lines, green or red (`tools/toon.c`);
- `glitch()` — row-band tearing plus a channel split, drawn on the frame after the tonemap;
- `WU_SET_CITY` — road, crosswalk, curb, sidewalk, eight glass towers, MAIN ST plate, traffic light,
  stand, and a car whose position is a function of the shot clock (`tools/film_sets.c`);
- a daylight rig for a concrete-and-glass street rather than a woodland (`tools/film_light.c`).

The film built against it is `MAIN ST` (`docs/MAIN_ST.md`, `renders/main_st.mp4`): 20 shots cut from
the narrator's own word timings, 540×960, one voice.
