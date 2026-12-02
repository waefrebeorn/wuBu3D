# IDEAS — new premises, and the rules they have to obey

The last three films were one street, one crossing and one guard. That is a rut, not a style. These are six premises
that share nothing with them, and each one is written with the **opening frame** decided first, because the first frame
is the advertisement: on a feed that autoplays muted in a scroll it is on screen before the sound and it is the only
frame most viewers will ever see.

**Nothing here opens on black.** Measured today on a 122-like reference (`justblox12`, 127.99 s, 103 cuts): its frame 0
is **luma 114.4**, fully lit, no ramp. Ours were **luma 16** — a quarter second of black on the front of every film this
tree has ever made. The fade is gone from `toon.c` and `make first_frame` now fails any clip whose frame 0 is under 40,
or under 60% of its own steady state.

## The six

**1. My grandmother's clock runs backwards.**
- *Frame 1:* the clock face filling a third of the frame, lit, its second hand moving anticlockwise, her kitchen behind it.
- *Promise:* a clock that keeps perfect time going the wrong way.
- *Callbacks:* the clock, the hour, the hand, the kitchen table.
- *The turn:* it is not counting backwards — it is counting **down** to something, and the number matches the days she
  has left of the medication in the cupboard.
- *Button:* the clock is right.

**2. The vending machine only takes exact change.**
- *Frame 1:* the machine's slot in close-up, one coin going in, a hand in frame.
- *Promise:* it refuses every coin that is not exact.
- *Callbacks:* the slot, the coin, the number, the row of packets.
- *The turn:* the one packet it ever gives out is the thing you lost in the building last year, still cold.
- *Button:* it takes exact change, and you keep coming back with coins.

**3. Somebody shovels my walk before I wake.**
- *Frame 1:* a cleared path in fresh snow, from the door to the road, nobody in it.
- *Promise:* someone is doing it before dawn, every morning.
- *Callbacks:* the shovel, the snow, the path, the door.
- *The turn:* the footprints coming back from the road are the same size as mine, and they start at my door.
- *Button:* I shovel it myself now, and I still find it done.

**4. The laundromat closes at one. I still hear a machine.**
- *Frame 1:* the drum of one machine turning in a dark row, lit by the street outside.
- *Promise:* one machine runs an hour after closing.
- *Callbacks:* the machine, the drum, the quarters, the row.
- *The turn:* the load in it is mine — folded, warm, and it is the shirt I am wearing.
- *Button:* I stopped going at one. The machine did not stop.

**5. My dog barks at the top of the stairs.**
- *Frame 1:* the dog at the top landing, ears up, mouth open mid-bark, stairs below it.
- *Promise:* every night, at the same stair.
- *Callbacks:* the bark, the landing, the stair, the door.
- *The turn:* it is not barking at the door. It is barking at the **stair**, and the stair has thirteen steps in the
  morning and fourteen at night.
- *Button:* I count them before I go up now.

**6. Everyone in the building got the same letter.**
- *Frame 1:* one opened envelope, letter half out, on a kitchen table with a second envelope under it.
- *Promise:* identical letters, different flats.
- *Callbacks:* the letter, the date, the name, the building.
- *The turn:* mine has tomorrow's date on it, and it is in my handwriting.
- *Button:* I have not opened the second one.

## The rules these are written to (from the corpus, not from taste)

- **Open lit and open on the subject.** Frame 0 luma above 60% of the film's own mean; the picture, not a title card.
  Reference measured today: 114.4 on frame 0, 88.2 mean for the film.
- **Cut every 1.0–1.3 s.** The same reference: 103 cuts in 128 s, mean 1.23, median 1.08, shortest 0.37, longest 3.30.
  film2 runs mean 1.46 — slower than the films it competes with.
- **A promise in the first two seconds, paid inside forty.** `story_shape` on the cards before a frame is rendered;
  callback ≥ 0.40, dead stretch ≤ 5 s.
- **Three callbacks and one turn.** Every idea above repeats at least three nouns and turns exactly once. A second turn
  is a different film.
- **One location.** The failure mode in this tree is a set that cannot carry a second room; a premise that needs two
  rooms needs two films.
- **The look is darker than ours.** The reference measures luma 88.2 / saturation 0.333 against film2's 102.8 / 0.535.
  We are not wrong to be inside the band; we are wrong to sit at its top every time.
