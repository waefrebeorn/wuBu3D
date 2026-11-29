# WHY TRAFFIC LIGHTS ARE RED, AMBER, GREEN — the film

`renders/why_red_amber.mp4` · 540×960 · 30 fps · ~53 s · 17 shots · 60 captions · one narrator.
Built in the lane of refs 17 and 18 (`docs/WHY_LANE.md`), on a railway at dusk (`WU_SET_RAIL`) and the
street from `MAIN ST` (`WU_SET_CITY`).

## The claim, and where it comes from

Checked, and one popular claim deliberately dropped:

- railways ran **red for stop, white for go, green for caution** from the 1830s — Cecil Adams, *The Straight
  Dope* (1986), repeated by todayifoundout; the same colour order is standard railway history;
- the *reason* white was dropped is that the system could **fail into GO** — a coloured lens in front of a lamp
  can fall out and show white, and white meant go. This is the argument the sources actually make;
- **the dated version of that story is not solid.** "In 1914 a red lens fell out and two trains crashed" traces
  to Straight Dope and is described by a History StackExchange answer as showing "all the classic signs of an
  urban legend that gets vaguer and vaguer the farther back you trace it". So the film shows the *mechanism* —
  a lens missing, white behind it, and a locomotive that reads it as clear — and never dates it;
- after that the railways swapped to **green for go and yellow for caution**;
- **1868**, London, outside Parliament: J.P. Knight's semaphore with red/green gas lamps — *Wikipedia, History of
  traffic lights*;
- **1917**, Detroit: police officer **William Potts** devised the amber phase because two-colour signals "did not
  leave drivers sufficient time to stop at high speeds"; **1920** he designed the first four-way three-lens
  signal — *Wikipedia, William Potts (inventor)*.

## Beat sheet

| # | narration | set | signal state |
|---|---|---|---|
| 1 | A white light used to mean go. That was the problem. | RAIL | red + white, tag `WHITE = GO` |
| 2 | Railways ran on two colours since the 1830s: | RAIL | red + white |
| 3 | The lamp behind it was white, and white meant go. | RAIL | incident, close on the white lamp |
| 4 | Railways had run on two colours since the 1830s: | RAIL | red + white |
| 5 | red for stop, white for go. | RAIL | red + white, tag `RED = STOP` |
| 6 | But white is also what a broken signal looks like. | RAIL | red + white |
| 7 | So they swapped it: green for go, | RAIL | red + green, tag `GREEN = GO` |
| 8 | and yellow, because it looks like neither. | RAIL | red + amber + green |
| 9 | In 1868, London copied the railways outside Parliament. | CITY | the street signal |
| 10 | Red, green, nothing in between. | CITY | |
| 11 | Then cars got fast, and two colours gave no time to stop. | CITY | |
| 12 | In 1917, a Detroit policeman added a third lamp. | RAIL | three lenses, Potts with a tag |
| 13 | Amber: red is coming. | RAIL | close on the amber |
| 14 | William Potts drew the first four-way, three-lens signal in 1920. | RAIL | three lenses + panel `FOUR-WAY / THREE LENS / 1920` |
| 15 | Red, amber, green. | CITY | |
| 16 | It has not changed since. | CITY | |
| 17 | Now you know why the middle one is yellow. | RAIL | close on the three-lens head |

## The one new thing the engine needed

A signal whose lamp count and colour changes per shot. That is `film_set_lamp()` and `film_set_train()` in
`tools/film_sets.c`: state that belongs to the shot but not to the public `FilmShot` record, because a room does
not need to know what a railway is. Four states — `0` red+white, `1` red+green, `2` red+amber+green, `3` the
1914 incident with the red lens missing — and the train's position on the shot clock.

## Known rough edges

- The rail set is a dusk scene lit by one warm key; the locomotive reads as a mass with wheels at wide framing
  and better up close. It is a prop, not a character.
- Only one character appears (Potts, twice). The lane is about the object, so that is the right count — but it
  means the film lives entirely on the clarity of the signal and the words.
- `MAIN ST`'s plate and the stand card sample the same tile with opposite axes; the set now builds two variants
  (`st_tex`, `st_tex2`) rather than arguing with the sampler. See `docs/STREET_SET_NOTES.md`.
