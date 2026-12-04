# Captions do not follow the picture, and ours didn't

Measured 2026-12-04 on the six documents in `films/`. Every one of them carried a caption track that was **longer than
its own edit**, because the two lengths are computed by different things and nothing compared them:

| film | caption track | edit (sum of shots) | over by |
|---|---|---|---|
| THE GREEN | 31.64 s | 27.80 s | 14 % |
| THE MARK | 27.31 s | 26.60 s | 3 % |
| THE CLOSED | 28.14 s | 23.70 s | 19 % |
| streetlight | 36.13 s | 22.30 s | **62 %** |
| THE LAMP HILL | 85.47 s | 57.50 s | **49 %** |
| notforme | 59.27 s | 38.00 s | **56 %** |

Beat times come from the line/voice estimate; shot durations come from the document's edit. Where the edit is shorter,
every caption is early relative to the picture and the last minutes carry no caption at all. THE LAMP HILL ran
**twenty-eight seconds** of captions into a film that had already ended.

## What the trade does

Captions are not attached to picture; they are a separate track that has to be *conformed* when the cut changes. A
picture revision produces a change list, and the caption track is retimed against it — [Change Lists: Picture Revisions
and Reconform](https://new-cinema.com/en/glossary/editing/change-list/). Tools exist for exactly this pass and describe
the job the same way: carry the subtitles through the edit, trace every cut, and check for lines that were repeated or
dropped — [Caption Conform](https://artwaste.land/tools/caption-conform/).

The failure mode has a name and a diagnostic. A fixed offset fixes a constant delay; **progressive drift** is a
different fault and needs the track retimed against the edit, not shifted
([fixing early/late caption timing](https://capcutguide.com/fix-capcut-caption-timing/), [sync and retime
captions](https://www.brevidy.pro/docs/captions/sync)). Ours was progressive: the error grew with time because the two
tracks had different total lengths.

## What this engine does now

Two steps, both in `filmc`'s caption emission, both printed to stderr when they fire:

1. **Scale onto the edit.** `cap_scale = edit_len / beat_end` when the track overruns. This preserves relative spacing
   and puts every line inside the picture. It does not fix a caption landing mid-shot, which is the visible half.
2. **Snap to the cut.** A line starting within 0.30 s of a cut starts *on* the cut, and no line runs past the next cut.
   The words and the boundaries they belong to are the two things a conform has to preserve.

## And the text was still clipped

Conforming the timing puts the right cue on the right shot; it does not make the cue fit the plate. The HUD sets 24
characters and the films' lines are 30-37, so "THE SIGNAL'S BEEN RED MY WHOLE LIFE." was drawn as "the signal's" and "AND A
RED LIGHT MEANS SOMETHING IS COMING" as "a red" -- measured on the masters, one frame after each cut. Lines are now split
at word boundaries to the plate width, each chunk taking a share of the line's window proportional to its characters.

## The gate that found it

`tools/script_check.c` — a C port of `tools/toon_script_check.py`, both run on the same 21 headers and diffed before the
Makefile target was switched. The Python version was itself checking three things that are not true of this format
(shot durations against `TOON_TOTAL`, which is the narration length and not the edit; every caption in the file against
one running "previous end" when a header carries **two** caption tables; the 24-character HUD limit applied to the line
track). It failed on 10 of 21 headers with hundreds of lines, so nobody could use it — a gate that is always red is not
a gate.

It now reports **17/17 live headers clean**, with four orphan artefacts (`sl_test`, `sl_t2`, `film4`, `nine` — no
document left in `films/`) named and printed rather than silently accepted.
