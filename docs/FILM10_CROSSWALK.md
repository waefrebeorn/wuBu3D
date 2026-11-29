# FILM 10 — "Why Crosswalks Have Stripes"

Sources: Wikipedia *Zebra crossing* §History (accessed 2026-11-29), which cites Smithsonian Magazine (Eschner, *A
Short History of the Crosswalk*) for the 1951 Slough installation and the UK *Road Traffic Act 1934* for the
Belisha beacons.

## Checked facts

- Pedestrian crossings marked with **upright Belisha beacons** (the flashing orange globes) had been in use in
  Britain since the 1930s, introduced under **section 18 of the Road Traffic Act 1934**.
- The **first zebra crossing in the world** was installed on **Slough High Street, 31 October 1951**.
- The name is the coat: the stripes resemble a zebra's.
- In the UK and some European countries the stripes are found **only at unsignalised crossings**, and there they
  mean **absolute pedestrian priority**; in North America and much of continental Europe they appear at any
  crossing and may not imply priority.
- The Abbey Road crossing on the *Abbey Road* album cover is a zebra crossing with belisha beacons.

## The film's turn

**The stripes are not decoration, they are a legal status.** Before 1951 a British pedestrian crossing was
marked by two poles with orange globes — the beacon warned drivers that people crossed there, and nothing more.
The paint arrived to say *you must stop*, and it says that only where there are no lights to say it for you.

## Beats (one-word captions)

1. `Stripes` — "The stripes on a crossing are not a decoration."
2. `1934` — "Britain had crossings before the paint: two poles with orange globes."
3. `Beacon` — "Belisha beacons, from the 1934 Road Traffic Act."
4. `Globe` — "They warned you that people crossed here. They did not make you stop."
5. `1951` — "October 1951. Slough High Street."
6. `First` — "The first zebra crossing in the world."
7. `Zebra` — "Named for the coat."
8. `Priority` — "The paint is a legal status: on a zebra, the pedestrian goes first."
9. `Only` — "Which is why in Britain the stripes only appear where there are no signals."
10. `Signals` — "Where there are lights, the lights do the telling."
11. `Elsewhere` — "America paints stripes anywhere — and they may not mean priority at all."
12. `Paint` — "So the stripes are a law, drawn in white."
13. `Road` — "The Abbey Road cover is one of these. Four men, one law, painted down."

## Staging

The set already has a crosswalk (`for (int k = 0; k < 7; ...)` of white stripes in the street builder). The film
does not need a new prop; it needs the **beacons**: two posts with orange globes, which is `box_quads` plus a
`disc_quads_v` globe each.

- Beat 2–4 are the "before": stripes absent (`film_set_crosswalk(0)`), beacons present.
- Beat 5 onward: stripes present, beacons kept (they are still required in the UK alongside zebras).
- Beat 11 is the only shot that should look American: stripes with a signal head in frame.

## Engine additions

- `film_set_crosswalk(int on)` — the 7-stripe loop is currently unconditional.
- `mk_beacon()` — post + orange globe (emissive), so the 1934 crossing can be shown before the paint.
