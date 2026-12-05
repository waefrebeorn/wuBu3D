# The scene model: Lego, not a bag of nouns

The shot record has been a list of **one field per prop that ever appeared in a film**. `bus_mode`, `train_x10`,
`train_two`, `car_x`, `hy_body`, `hy_cap`, `cross_on`, `beacon_on`, `signmode`, `cover_on`, `centre_mode`, `lamp`, `post`,
`stand_on`, `chalk`, `rain`, `score`, `fx`. Every one of those is a noun baked into the schema, and each cost a field in
the record, an argument in the emitter's format string, a copy in `filmc.c`, and a line in `toon.c`. That is why a film
cannot have a bus: the schema has no idea what a bus is, only a switch called `bus_mode` that no document can reach.

Three faults follow from it, and they are the same fault seen from three sides:

1. **A prop's place is inside the prop.** `film_street_bus` carried `v3(-6.50f, 1.42f, -4.60f)` in its own body, so a
   document could switch the bus on and see nothing change on camera — the vehicle was always parked at one spot, framed
   or not. A prop that decides where it stands cannot be staged.
2. **A prop's existence is a field.** Adding a bench, a bin, a phone box, a second vehicle, a market stall means editing
   four files and the emitter's format string. That is a schema change for a piece of dressing.
3. **The record has two definitions.** `tools/toon_shot.h` and each film's generated header disagree, and the renderer
   guards the disagreement with `#ifdef TOON_HAS_BUS` / `TOON_HAS_COVER` / `TOON_HAS_HYDRANT`. A field that only exists
   when a macro says so is a field that silently does not exist — which is exactly how the bus, `film10` and the hydrant
   all came to be unreachable while the code looked correct.

## The model

A shot is not a list of nouns. It is:

```
shot = set + objects[] + cast[] + camera + light + line
object = { kind, x, y, z, yaw, scale, state }
```

`kind` is a string the renderer's prop table resolves. `state` is whatever that kind needs — a bus door open, a lamp
lit, a crossing beacon flashing. Nothing in the record names "bus": the document lists an object of kind `bus`, and the
same door admits a bench, a bin, a market stall and a second vehicle without touching the schema.

The set stays an id (`set: 5`) because a set is background, not a subject; sets are already a table and adding one is a
case in the renderer, which is the cost the header comment already accepted.

## Where it stands

Done, this session:

- `props: [{ "kind": "bus", "mode": 1, "x": 2.4, "z": -0.6 }]` parses in `filmc.c`, lands on the shot record, and reaches
  `film_street_bus` through `film_set_bus` / `film_set_bus_place`. The builder no longer carries a position.
- `bus_mode` and `bus_x`/`bus_z` are the **first two fields chosen by a document rather than by a film**, and they sit
  last in the record so no existing positional initialiser moved.
- The `#ifdef TOON_HAS_BUS` guard is gone: a field that exists only under a macro is a field the renderer can silently
  not see.

Verified by eye: frame 600 of `twobit`, the line "The bus came", now contains a vehicle that the document placed. The
object is still crude — a box with a window band and four discs for wheels, seen head-on at chest height, so it reads as a
slab behind the cast rather than a bus beside them. That is the *model's* problem, not the plumbing's, and it is now
visible in a frame instead of being invisible in a schema.

## The migration map

Every legacy field already has the object it really wanted to be. The adapter in `filmc.c` reads `props[]` first and
writes the legacy field only when no prop of that kind was named, so all six existing films keep their exact bytes.

| legacy field | becomes | notes |
|---|---|---|
| `bus_mode` | `{kind:"bus", mode}` | done |
| `car_x` | `{kind:"car", x}` | the passing car is a prop on a rail, not a scene setting |
| `train_x10` / `train_two` | `{kind:"train", x10, cars}` | rail set only — the kind may carry a `set_ok` list |
| `lamp` | `{kind:"signal", state}` | a signal's lamp state is object state, not a shot property |
| `post` | `{kind:"lamppost", brightness}` | |
| `stand_on` | `{kind:"stand", state}` | |
| `hy_body` / `hy_cap` | `{kind:"hydrant", body, cap}` | |
| `cross_on` / `beacon_on` | `{kind:"crosswalk", painted, beacon}` | |
| `signmode` | `{kind:"sign", mode}` | |
| `cover_on` | `{kind:"manhole", open}` | |
| `centre_mode` | `{kind:"median", mode}` | |
| `chalk` | `{kind:"chalk_mark", on}` | |
| `rain` | weather, not a prop | stays on the film, not the shot |

The end state is one struct in one header, a prop table in the renderer, and a document that says **what is in the shot**
rather than **which film this is**. Until then the adapter is the door: new work goes through `props[]`, and every legacy
field it replaces is deleted the same day its last document migrates.
