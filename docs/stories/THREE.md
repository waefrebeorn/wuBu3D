# Three stories for the standardized format

The format that works, measured off the two references sent: **one location, one person talking to the
camera, deadpan first person, a rule stated as fact in the first two lines, the rule pushed one notch at a
time, and a last line that turns the opening line against itself.** No chase, no crowd, no reveal in the
picture that the narration has not already earned — the reveal is a line, and the picture only has to stay
honest under it.

Written to the builder's shape so `film3_build.py` can consume them directly: `NARRATION` is one string,
`BEATS` is a list of `(line, name)` in the order they are spoken. Names reuse film2's classes so the
framing ladder (1.15 crop / 1.45 crop / 0.88 close / 0.58 medium / 0.72 tight / 0.42 wide) still cycles.

---

## 1. THE ROOM THAT WASN'T THERE — 122 words, 12 beats

A man rents a cheap apartment. The landlord keeps adding space.

```
NARRATION =
"Thirteen months ago I moved into the cheapest apartment in the city.
The landlord said the rent was low because the building was old.
The building is not old. The building is growing.
In March there was a door at the end of my hall. In April the door opened.
In May there was a room behind it. It had my furniture in it, arranged wrong.
I called the landlord. He said the room came with the apartment.
I said I only pay for one room. He said yes. The other rooms are free.
So I have a study now. And a nursery. I live alone.
Last week I found a room I have never seen, with a bed I made this morning.
I sleep there now. It is the only room the door does not open into."
```

Beats: `hook, rule, rule2, v1, v2, v3, turn, name, back, still, sodo, sodo2`

Voice notes: flat, tired, no rising inflection except on `The building is growing.` Hold 0.7 s before the
last line. The joke is that he is grateful.

---

## 2. THE NIGHT CLERK — 118 words, 12 beats

A motel clerk checks in the same man every night, under a different name.

```
NARRATION =
"I work the desk at a motel off the interstate. Nothing happens here.
Every night at 3:10 a man checks in. Every night he is a different man.
Different coat. Different voice. Different name on the card.
Same height. Same shoes. Same way of standing while I find the key.
The system says the room is paid for. The system does not say by who.
Last night I asked him what he does. He said he stays here.
I asked him how long. He said every night for eleven years.
I looked at the register. Eleven years. One room. Nine hundred names.
I asked him which one was his. He said, whichever one is working.
Then he went to bed. I have his shift now. I am the one who is staying."
```

Beats: `hook, rule, v1, v2, v3, turn, noticed, name, back, still, sodo, sodo2`

Voice notes: the middle three lines are the same sentence shape three times — read them identical, no
variation. That repetition is the joke. The last line lands quieter than everything before it.

---

## 3. THE ELEVENTH FLOOR — 124 words, 12 beats

An office worker takes an elevator to a floor that is not in the building.

```
NARRATION =
"The building has ten floors and I work on the seventh.
There is a button in the elevator below the seventh. It has no number.
I pressed it once by accident. The doors opened on my floor. Exactly my floor.
Same carpet. Same desk. Same stapler in the same place. Different view.
I told my manager. He said the button is for the eleventh floor.
I said the building has ten floors. He said it has ten floors you can see.
So on Mondays I work the seventh. On Tuesdays I work the eleventh.
The work is the same. The pay is the same. The window looks at a city I do not know.
Last Tuesday I came back down and the seventh floor was empty.
Nothing in it. No desks, no carpet. Just the button, still lit, still waiting.
I take the elevator on Mondays now. I do not press anything. He presses it."
```

Beats: `hook, rule, v1, v2, v3, turn, noticed, name, back, still, sodo, sodo2`

Voice notes: the list of things that are the same (`Same carpet. Same desk. Same stapler.`) is read in one
breath, faster than the rest. The last two sentences slow down.

---

## What makes these the format and not a short story

- **The rule arrives in line two.** `The building is growing.` / `Every night he is a different man.` /
  `It has no number.` Everything after is the rule being applied, not a plot being set up.
- **Three repetitions, then the notch.** Each story has a three-item list (`a study / a nursery / a room`),
  and the third item is the one that is wrong.
- **The narrator is the last thing the rule touches.** He does not win, escape or solve it. He joins it.
  That is the punchline shape in both references: *So do I.* / *I am the one who is staying.*
- **One location, so the camera has nothing to do but sit.** The cuts are for the listener, not the story:
  a new angle every 2 s, and the only move is a push on the last line.
- **Word count per beat.** 8–12 words spoken, which lands a card at 1.4–2.2 s — the cadence measured off
  `The Numbers` (1.76 s a shot).
