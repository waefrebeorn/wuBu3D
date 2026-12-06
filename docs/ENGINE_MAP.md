# Engine map — which binary is built from which sources

The lesson that produced this file: several changes were made to `tools/film_cut.c` — the gait gate, a footfall event
emitter, a `cast` probe — and **none of them ran**, because `twobit` does not link `film_cut.c` at all. The edits compiled
(the file is part of other targets) and the prints were silent, which reads exactly like "the condition is false" until
you check the build.

## Rule

Before editing a renderer, confirm the target links the file:

    make -n twobit | tr ' ' '\n' | grep film_cut      # prints nothing -> film_cut is not in twobit

## twobit / the toon family

    tools/toon.c            the renderer: positional args, shot loop, camera, cues_to_wav call
    tools/film_sets*.c      sets (city, woods, rail, sky)
    tools/film_street*.c    street geometry, dressing, props, crowd
    tools/film_light.c      lighting rig
    tools/film_post.c       post chain
    tools/film_finish.c     finish
    tools/film_grade.c      grade
    tools/film_cast*.c      the cast and its body/face builder
    tools/film_gait.c       walk clip, gait_pose, gait_speed, gait_step_time
    tools/film_framing.c    framing stages
    tools/film_shadow.c     shadows

## tools/film_cut.c — a DIFFERENT film tool

It has its own gait-measurement block, its own cue path and its own `cast` handling, and it is **not** part of `twobit`.
A change there cannot affect this film. When a renderer fix appears to do nothing, check this first.

## Where a footfall belongs in the toon path

- the walk is applied around the camera-travels-with-walk block in `tools/toon.c` (~line 526 in this revision)
- the soundtrack is written by `film_cues_to_wav` at `tools/toon.c:1449`
- the event list itself lives in `src/wu_film.c` (`film_event_add`, sorted on insert), and `film_cues_to_wav` already mixes
  `WU_TRACK_WORLD` events from the pools in `assets/sfx/manifest.txt`

So the remaining work is in `tools/toon.c`, not in `film_cut.c`: stamp a `WU_EV_STEP_PAVEMENT` event per stance contact off
`gait_step_time()`, and hand the film record to `film_cues_to_wav` with those events already in it.
