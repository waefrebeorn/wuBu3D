/* wu_space — the room: a delay line and a reverb, the two units that stop a sound from happening in a vacuum.

`wu_dsp` holds the allocation-free primitives (an oscillator, an envelope, a filter, a limiter). These two are a
different kind of thing: they own memory proportional to their delay time, they keep state across calls, and they are
only useful as a pair — a whoosh needs a delay to become a movement and a reverb to become a place. So: one module,
two units, both opaque, both allocated once.

**Design taken from `waefrebeorn/big-mac`**: `wb_delay.c` (stereo circular buffer, up to 2 s, lowpass in the feedback
path, dry/wet mix) and `wb_reverb.c` (four parallel comb delays into two series allpasses, stereo). Reimplemented here
with three deliberate differences, each of which the tests hold me to:

  * **The reverb is an FDN, not four independent combs.** Four delay lines fed back through a Householder matrix
    (`-2/N` on the diagonal, 1 elsewhere) mix into each other every sample, so the tail is dense instead of four
    distinct pitches ringing against each other. big-mac's comb version is simpler and its docs call it a feedback
    delay network; this is the thing that name means.
  * **Every unit reports its own numbers.** `verb_rt60()` measures the decay the network actually produces from its
    feedback gain rather than trusting the parameter, and `delay_samples()` returns the integer delay the line is
    really using — a fractional time on an integer buffer is a lie that shows up as a pitch shift.
  * **Silence in gives silence out.** A delay with feedback < 1 and a reverb with decay < 1 must both decay to zero;
    the tests run a second of silence after an impulse and require the output under 1e-4. A unit that self-oscillates
    is not a room, it is an instrument, and it would ruin every mix it is inserted into.

Integer delays only: resampling a delay line to hit an exact millisecond count costs more than it buys at this
sample rate, and an integer delay is exact, which is what a test can hold onto.
*/
#ifndef WU_WU_SPACE_H
#define WU_WU_SPACE_H

#include <math.h>

typedef struct WuDelay WuDelay;
typedef struct WuVerb WuVerb;

/* Delay line up to `max_s` seconds at `sr`. Returns NULL on bad arguments or allocation failure. */
WuDelay *delay_new(float sr, float max_s);
void     delay_free(WuDelay *d);
/* time in seconds (clamped into the buffer), feedback 0..0.99, mix 0 = dry, 1 = wet. */
void     delay_set(WuDelay *d, float time_s, float feedback, float mix);
/* 0 = no lowpass (exact geometric echoes), toward 1 = each repeat darker. */
void     delay_set_damp(WuDelay *d, float amt);
int      delay_samples(const WuDelay *d);          /* the integer delay actually in use */
float    delay_next(WuDelay *d, float x);          /* mono; call twice with the same args for two identical channels */

/* Reverb: FDN core, `lines` = 4 or 8 (clamped to 4), plus input diffusion. */
WuVerb *verb_new(float sr, int lines);
void    verb_free(WuVerb *v);
/* decay_s is the RT60 you want. mix 0..1. damping 0..1 (0 = bright tail, 1 = dark). */
void    verb_set(WuVerb *v, float decay_s, float damping, float mix);
float   verb_rt60(const WuVerb *v);                /* what the network will actually do, measured not assumed */
/* One stereo frame in, one out. L and R must be different pointers. */
void    verb_frame(WuVerb *v, float *l, float *r);

#endif /* WU_WU_SPACE_H */
