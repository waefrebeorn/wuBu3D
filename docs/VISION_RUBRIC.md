# VISION RUBRIC — how a frame gets reviewed

A broad question ("does this look right?") gets a broad answer, and broad answers are compliments. This is the prompt
structure every frame review uses from now on. It is deliberately hostile: the reviewer's job is to find the defect, and
"looks good" is only allowed after every line below has been checked and named.

## The procedure

1. **State what the frame contains** before judging it — count figures, props, ground surfaces, light direction. A claim
   about quality that does not first establish what is on screen is a guess.
2. **Walk the checklist** (below) in order. For every line answer `PASS`, `FAIL`, or `N/A — reason`. No line may be
   skipped on the grounds that nothing looks wrong.
3. **Quantify the failure in the picture**, not in adjectives: "legs end 40 px above the ground plane", "head is 1.4x the
   torso width", "bench rail crosses the sitter at the waist".
4. **Rank the failures** by how far they are from acceptable, and name the single worst one.
5. Only then say what is right, and only for the lines that passed.

## Checklist

### Contact and grounding
1. Does every figure's lowest vertex meet the visible ground surface, with no band, gap or cut between? Where the feet and
   the ground meet, is there a shadow?
2. Do the seated figures' hips rest on the seat, thighs horizontal, shins vertical, feet on the floor?
3. Does every prop rest on the surface it belongs to — no bench legs in the air, no bins sunk, no rail floating?
4. Is there a shadow under every object that touches the ground, and does its direction agree with the light?

### Proportion
5. Head height as a fraction of total figure height — name the fraction you see. 12–18% reads as an adult; above 20% is a
   bobblehead.
6. Chest width against head width, leg length against torso length, arm length against "fingertips reach mid-thigh".
7. Do the background figures and the main figure share the same proportion language? A crowd of adults must not be a crowd
   of children standing next to a giant.
8. Props: bench seat around knee height (0.40–0.48 m), bin roughly waist height, door taller than a person, windows at
   head height on the facade they belong to.

### Occlusion and clipping
9. Does anything intersect a body — rail through a torso, post through a head, arm inside a wall?
10. Does any prop sit between a face and the lens at close range?
11. Are the figures' backs clear of walls and their feet clear of kerbs?

### Materials and surface
12. Does the ground read as a surface with a type — road, kerb, pavement, dirt — or as a flat colour field?
13. Are the building facades coherent: windows aligned in a grid, a roofline, a ground floor that differs from the upper
    storeys?
14. Is anything the same flat colour across an entire large area?

### Light and shading
15. Is the key direction consistent on every object? Which way do shadows fall?
16. Are there at least three tonal steps on a rounded form, or is every face one flat value?
17. Is the sky a gradient or a flat fill, and does it match the light on the ground?

### Composition and gaze
18. Where is the subject in frame, and does anything compete with him at the same size and contrast?
19. Does the frame have foreground, middle and background depth, or is everything on one plane?

## Failure log

Every FAIL becomes a line in `docs/VISION_FAILURES.md` with the frame, the line number above, the measurement in the
picture, and what changed to fix it. A failure that is fixed without being written down will be reintroduced.
