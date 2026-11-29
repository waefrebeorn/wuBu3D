# FILM 7 — "Why Fire Hydrants Are Different Colours"

Source: MTAS (University of Tennessee) *Marking All Fire Hydrants*, ref MTAS-1900, reviewed 2026-07-17, citing
**NFPA 291, Recommended Practice for Water Flow Testing and Marking of Hydrants, 2025 edition** (§5.2.1.1–5.2.1.5,
Table 5.1). All numbers below are that table, not folklore.

## The two answers

A hydrant carries **two** colour codes and they answer two different questions:

1. **The body** says *whose water this is*: municipal = **chrome yellow**, private = **red**, non-potable =
   **violet** (the international colour for non-drinkable water).
2. **The bonnet and nozzle caps** say *how much water you will get*, measured at **20 psi residual pressure**:

| colour | class | flow at 20 psi |
|---|---|---|
| blue | AA | 1,500 gpm or more |
| green | A | 1,000 – 1,499 gpm |
| orange | B | 500 – 999 gpm |
| red | C | below 500 gpm |

## The detail that makes it a film

NFPA's own warning: the biggest mistake in colour-coding is **not reducing the flow to 20 psi** before picking the
colour — done wrong, up to **50% of hydrants in a system** can carry the wrong class. So the paint is a
measurement, and a measurement done lazily is a lie a firefighter reads at 3 a.m.

Also: NFPA recommends **reflective** paint so the colours read at night, and stencilling the rated capacity on
high-volume hydrants.

## Beats (one-word captions)

1. `Colour` — "A hydrant is not one colour. It is two."
2. `Body` — "The body says whose water it is."
3. `Yellow` — "Chrome yellow: the city's water."
4. `Red` — "Red: a private main."
5. `Violet` — "Violet: not drinking water. That is the international code."
6. `Caps` — "The caps say something else: how much you will get."
7. `Blue` — "Blue: fifteen hundred gallons a minute, or more."
8. `Green` — "Green: a thousand to fifteen hundred."
9. `Orange` — "Orange: five hundred to a thousand."
10. `Red` — "Red caps: under five hundred."
11. `Twenty` — "All of it measured at twenty psi left in the main."
12. `Half` — "Get that wrong and up to half the hydrants lie."
13. `Night` — "Which is why the paint is reflective, and why the number is stencilled on."
14. `Two` — "Two colours. One says whose. One says how much."

## Staging

- The city set already has a hydrant; the film needs it repainted **per shot**: body colour and cap colour as two
  independent parameters (`film_set_hydrant(body, cap)`), because the whole film is the pairing.
- The 20 psi beat wants a **gauge** prop — a small dial with a needle — or, failing that, a panel reading
  `20 PSI RESIDUAL`. A number is the point; do not stage it as a mood shot.
- The "half the hydrants lie" beat is the one place to show **rows of hydrants** with wrong caps — six in a line,
  three of them off-colour.

## Engine additions needed

- `film_set_hydrant(int body, int cap)` — 6 body presets, 4 cap presets, gated like `film_set_signmode`.
- A row-of-hydrants loop for the last act (`for i in 0..5` at 1.2 m spacing).
