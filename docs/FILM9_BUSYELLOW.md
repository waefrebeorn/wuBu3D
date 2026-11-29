# FILM 9 — "Why School Buses Are Yellow"

Source: Wikipedia *School bus yellow* §Origin (accessed 2026-11-29), citing Columbia University's obituary of
Frank W. Cyr and the New York Times ("Why the School Bus Never Comes in Red or Green", Barron, 2013).

## Checked facts

- **April 1939**: **Frank W. Cyr**, a professor at **Teachers College, Columbia University**, organises a
  conference that sets **44 uniform national standards** for American school buses — including the body colour.
- The conference was funded by a **$5,000 grant**; attendees included transportation officials from **all 48
  states**, bus chassis and body manufacturers, and paint experts from **DuPont** and **Pittsburgh Paints**.
- The yellow-orange was chosen because **black lettering on it was most legible in semi-darkness**, because it was
  conspicuous at a distance, and because it was unusual enough to become associated with school buses — so a
  driver reads "children" before reading anything else.
- The colour's official name was **"National School Bus Chrome"** (it was literally chrome yellow pigment, lead
  chromate); it is now **"National School Bus Glossy Yellow"** because the original pigment was toxic.
- Cyr became known as the **"Father of the Yellow School Bus"**.

## The film's line

**Forty-eight states, one professor, five thousand dollars.** The colour was not chosen to be cheerful; it was
chosen because black letters read on it in half-dark, and because no other vehicle was that colour.

## Beats (one-word captions)

1. `Yellow` — "School buses are yellow for one reason, and it is not cheerfulness."
2. `1939` — "April 1939. A professor at Columbia calls a conference."
3. `Cyr` — "Frank Cyr. Teachers College."
4. `Five` — "It was funded by a five thousand dollar grant."
5. `FortyEight` — "Officials from all forty-eight states came."
6. `Paint` — "DuPont and Pittsburgh Paints sent the paint experts."
7. `Standards` — "They wrote forty-four standards. One of them was the colour."
8. `Dark` — "Black letters read best on that yellow in half-dark."
9. `Distance` — "It is conspicuous a long way off."
10. `Only` — "And no other vehicle is that colour, so it means one thing."
11. `Chrome` — "It was called National School Bus Chrome. It was lead chromate."
12. `Lead` — "The pigment was toxic, so the paint changed. The colour stayed."
13. `Father` — "They called Cyr the father of the yellow school bus."

## Staging

- The proof is **legibility**: the same black lettering on red, green and yellow, and only the yellow one readable
  in a dimmed shot. That needs a **bus body** prop the engine does not have: a long yellow box, a black window
  band, wheels from `disc_quads_v`, and a `SCHOOL BUS` plate.
- The 1939 beat wants **48 small state blocks** on a table (a grid of boxes) — cheap and it reads instantly as
  "every state".
- The lead-chromate beat is a **paint tin** (a small cylinder) with `CHROME YELLOW` on it.

## Engine additions

- `mk_bus()` built from `box_quads` + `disc_quads_v` wheels, with a `film_set_bus_colour(int)` so the same coach
  can be painted red / green / yellow for the legibility test.
- `film_set_bus(int on)` gate like the covers and the sign.
