# What this renderer needed to look like a street (and what it still does not)

Lessons from building `MAIN ST` — every one of them was a bug that shipped a frame first.

## Buffers

- **An RGB tile is `w * h * 3` bytes, not `w * h`.** `uint8_t st_px[512*128]` with a fill loop writing
  `p*3` walked 131 KB past the array and ASAN called it a heap overflow on the first frame of the first
  street shot. If a buffer is handed to `text_face_to_buffer`, its size in the declaration is pixels × 3.
- **A font taller than its tile writes past the bottom.** 40 px on a 64 px tile overflowed; the same face
  on a 128 px tile at 76 px is safe. Size the tile from the face, not from the aspect you want.

## Python that touches the tree

- **`open(p,'w').write(s)` truncates before it can fail.** A `TypeError` in the argument (a stray trailing
  comma making `s` a tuple) left a 350-line generator at 0 bytes. Write the whole file with the editor tool,
  or write to `p + '.tmp'` and `os.replace`. Never `open(...,'w')` and then compute.

## The set

- **A camera does not know about the props you just added.** Three separate shots were filled by a mailbox,
  a hydrant, and the stand itself, because the camera sat inside them. After adding a prop, re-render the
  shots whose cameras pass within a metre of it.
- **A flat card is only a stand from one angle.** The first stand was a single quad; its insert shot was a
  grey wall. Boxes (`box_quads`) give a lit face, a dark side and a silhouette.
- **White ground reads as snow.** The sidewalk was `0.80` grey under a bright sun, and every wide looked
  like a snowfield. Concrete is `0.56`, asphalt is `0.26`, and the exposure came down to `0.66`.
- **A street needs furniture and a horizon.** With nothing between the camera and the towers, a wide is one
  person on a white field. A bin, a bench, a mailbox, a hydrant and window frames give the eye a scale.

## HUD

- **A panel that covers the face is a wall, not a device.** 460×220 at 16% height swallowed the actor;
  404×176 at 11% sits above the head and the performance still reads.
- **A glitch that moves every band is a corrupt frame.** ~3% of bands, ±8 px, a channel split on one band in
  eight, fired on one frame in three — that is a tear; anything more is static.
- **Tags are cheap and they carry plot.** A 300×56 plate over a projected head position, drawn after the
  tonemap, is the whole device: it says who someone is, and when it changes it says the world changed.

## Edit

- **Captions of two words, three when the third is short.** "I SELL HOT / DOGS ON MAIN STREET" is a break the
  eye trips on; "I SELL / HOT DOGS / ON MAIN / STREET" is the genre.
- **Cut on the word, not on the bar.** Whisper word timestamps off the finished wav, beats aligned to those
  words, one shot per beat — 20 shots in 42 s, and every cut lands on a syllable the narrator actually says.
- **Reference loudness for this format is −16.7 LUFS integrated, LRA 2.5.** Master to −16 with `loudnorm`;
  a voice-over bed that is 4 dB quieter than the reference sounds amateur on a phone.
