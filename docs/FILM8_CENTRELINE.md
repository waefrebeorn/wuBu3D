# FILM 8 — "Who Painted The First Line Down The Middle Of A Road"

Source: Wikipedia *Lane* §History (accessed 2026-11-29), which cites Wayne County's own road-commission history
for Hines and the Michigan DOT page for his credit, and *The Royal Town of Sutton Coldfield — A Commemorative
History* (Jones, 1994) for the 1921 experiment.

## The honest answer is two people

- **1906**: the first Road Commission of **Wayne County, Michigan** is formed to make roads safer; Henry Ford
  serves on the board in its first year.
- **1909**: that commission builds the first concrete road (Woodard Avenue, Detroit).
- **1911**: it conceives the **highway centre line**. Its chairman, **Edward N. Hines**, is widely credited as the
  inventor of lane markings.
- **1917**: **Dr. June McCarroll**, a physician in Indio, California, paints lines on roads herself, after a truck
  runs her off the highway.
- **November 1924**: after years of lobbying by McCarroll and her allies, **California adopts line painting as
  policy** — the first state to do so.
- **1921**: the first European lane markings go down at an accident hotspot in **Sutton Coldfield**, near
  Birmingham; the experiment spreads and Great Britain standardises white lines.
- **1925**: Berlin paints white lane and edge lines. In the 1930s the autobahn standard specified **black** centre
  lines, because black reads better on pale concrete.
- **1939**: lane markings are standardised across the United States.

## The line that makes it a film

**The idea was drawn in 1911 and the paint arrived in 1924.** A road commission can conceive a marking; it takes a
doctor who was nearly killed to make a state pay for the paint. That is the story: invention is cheap, adoption is
political.

## Beats (one-word captions)

1. `Middle` — "The line down the middle of the road has two inventors."
2. `1906` — "Detroit, 1906. A county road commission, formed to stop people dying."
3. `Ford` — "Henry Ford sat on it in its first year."
4. `1911` — "In 1911 that commission drew the centre line."
5. `Hines` — "Edward Hines, its chairman, is credited with the idea."
6. `Idea` — "But an idea on a plan is not paint on a road."
7. `1917` — "1917. A doctor in Indio, California, gets run off the highway by a truck."
8. `McCarroll` — "June McCarroll starts painting lines herself."
9. `1924` — "She lobbies for seven years. In 1924, California adopts it."
10. `England` — "1921, Sutton Coldfield: the first lines in Europe, at one bad corner."
11. `Black` — "Germany used black lines. Black reads better on pale concrete."
12. `1939` — "By 1939 the whole country had lines."
13. `Paint` — "Two inventors. One drew it. One made them paint it."

## Staging

- The film needs **a road, a brush, and a stripe**. The city road already has a yellow centre line: the film can
  show it appearing (`film_set_centreline(int on)`) — absent in the 1906/1911 beats, present from 1924 on.
- The McCarroll beat wants her **on the road with a brush**, not in a meeting — same rule as the stop-sign film's
  1914 beat: one person doing the work beats a committee.
- The black-line beat is the only place to change the stripe colour (white → black → yellow), and that alone reads
  as "different country, different rule".

## Engine additions

- `film_set_centreline(int mode)`: 0 none, 1 white, 2 black, 3 yellow — and a `mc_carroll` pose is not needed, the
  existing POINT/LEAN poses carry it.
