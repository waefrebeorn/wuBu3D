# Every link in the chain, read (14 threads + the article)

Raw capture of each: `raw_thread_links.txt`, `raw_blender_claude_article.txt`. What each one actually teaches, and where
it contradicts the others.

## The one that names our failure

**Movez `@0xMovez` — "How to build a $1M AI animation studio" (2120879442008457700):**

> "Most people who try to make an AI series end up with one great clip and a stranger with the same name in the next one.
> They **render before they direct**. They pay for 1080p before they've seen a draft. They describe the character from memory
> every single time."
>
> "A video model has no memory. **So the studio is the memory.** The fix is to invert the order: direct everything on paper
> and in still images first, lock it, and only then let a video model touch it."

That is this project, exactly. Sixteen shots rendered, re-rendered and re-rendered — before a single still was ever drawn,
approved, or even described. Our engine is not the missing studio; the missing studio is the document.

His brief format is four lines and it is better than our nine lines of dialogue:

```
Character: [one line]
World:     [one line]
Engine:    [what goes wrong every episode]
Tone:      [e.g. 3D animated, soft light, no dialogue, gentle humor]
```

## The counter-argument to "code can't make characters"

**Nyxera `@Nyxera0x` (2118689860437315679)** builds mechanical animals **entirely in code** — "There is no 3D model and no
download: every shell, gear and fang is written as code" — and they are not toys. What changed:

> "The first time I asked Claude for a robot animal with nothing to work from, I got a generic toy. This tarantula came out
> of the same model. What changed is the input: **one picture**, and a job description instead of a prompt."

So the rule is narrower than "never code an organic form": **code without a reference gives a toy; code with a measurable
reference and a checklist does not.** Mechanical subjects (armour, gloss shells, panels, joints) code well. Flesh, cloth
folds and faces do not.

Their six pieces: the reference (one image, sets the look), the job description (one file), the checklist (10–12 numbered
lines per picture), the **still** (posed like the reference, graded line by line, **at least 3 rounds**), the page, the film.

## The pipeline rules that survive across all of them

1. **Direct first, render last.** Storyboard frames, approved, before any shot is rendered. (Movez)
2. **One reference image that can be measured.** Orthographic, flat, nothing cropped; `parts.json` in cm before geometry.
   (semichenkko 08/09)
3. **A job description file, not a prompt.** Units, origin, budget, material limit, "render beside the reference", max 3 fix
   rounds, and *when corrected, the correction goes into the file.* (semichenkko 07, Nyxera)
4. **A critic that is not the builder.** Fresh reader, render next to reference, at most 5 problems, each with a number in
   the fix. (semichenkko, everestchris6)
5. **Code for measurable, generator for sculpted** — but see Nyxera: code is also fine for mechanical forms *given* a
   reference. (semichenkko 06 vs Nyxera)
6. **The studio is the memory.** Character sheet, world sheet, tone, locked once, reused every episode. (Movez)
7. **Use the strongest reasoning model; let a second chat review every result; run Blender from the CLI.** (patch2ptach:
   three principles — reasoning model, two-angle review, CLI over MCP for tokens)

## What this means here, in one line each

- Stop rendering before directing: the next artifact is a **storyboard of stills**, approved, not a 25-second render.
- Stop inventing characters procedurally from nothing: either a measurable reference drives the geometry, or the character
  comes in from a sculpt.
- Stop describing the film from memory every time: the document is the memory, and it has to hold the world, the cast and
  the tone, not just the nine lines.
