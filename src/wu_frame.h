/* wu_frame — module of the wu3d engine (ranges [(845, 873), (874, 883), (916, 918), (2392, 2417), (2419, 2426)] of the former single TU). */
#ifndef WU_WU_FRAME_H
#define WU_WU_FRAME_H

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include "wu_math.h"
#include "wu_camera.h"
#include "wu_shadow_map.h"

#define FR_CH 3 /* RGB channels per pixel (stride of every colour buffer) */


/* the tag is named so other headers can forward-declare `struct Frame` instead of including this one — the reason
   wu_light.h does not drag the whole frame contract into every caller that only wants a rig */
typedef struct Frame {
    uint8_t *rgb;
    float *zb;
    float *nbuf;
    int w, h;
    /* Specular gain, 0 = off. A frame that never asks for it shades exactly as it did before the term existed, which is
       the only way a new lighting path can be added to a film that already has a baseline hash. */
    float spec_gain;
    float spec_rough;
    V3 lights[8];
    float lint[8];
    /* per-light colour, defaulted to white by frame_alloc. Zeroed instead, every scene would go black the first
       time a caller set a light without a colour — init must be explicit, not a fallback inside the shader. */
    V3 lcol[8];
    /* the shadow pass owns these; they are a pass, not part of the pixel contract */
    ShadowMap shadow;
    float fogd, fogh;
    V3 fogc;
    V3 absorb;   /* per-channel extinction per metre (underwater: red dies first); 0 = off, bit-identical path */
    /* Hemispheric ambient: sky above, ground bounce below, blended by the surface normal's y. This is the term whose
       absence made every canopy underside black (D-014). Zero by default, and the shader skips it when both are zero, so
       a frame that does not name an ambient is bit-for-bit what it was before the field existed. */
    V3 amb_sky, amb_ground;
    /* A directional light has no inverse-square falloff: the sun is 150 million km away and a tree 30 m further from it
       receives the same light. Without this the woodland's treeline was 11x darker than its foreground purely from
       distance, which reads as a lamp in a field. Zero by default. */
    uint8_t ldir[8];
    /* How much light survives full occlusion. 0.35 was tuned for a room with one key; outdoors the sky fills shadows and
       a 0.35 floor makes them read as holes. Zero means "use the built-in 0.35", so a frame that does not set it keeps the
       exact expression it had before this field existed. */
    float shadow_floor;
    /* World-space radius of the shadow-casting light, in metres. 0 = a point light: the shadow edge is one texel wide
       and the existing PCF path runs unchanged. Anything larger enables the blocker search in shadow_at_taps(), which
       is what actually produces a penumbra — a light with no size cannot have a soft edge. */
    float shadow_radius;
    /* Ink line weight by view depth: full strength at ink_near, attenuated to ink_far_scale at ink_far
       and held there. A close-up and a wide shot must not carry the same line; a line that fades to
       nothing reads as a hole in the object, so the curve has a floor instead of a zero. */
    float ink_near, ink_far, ink_far_scale;
    /* Minimum contrast the ink line keeps against the surface it sits on, in 8-bit levels, at full
       depth weight. A multiplier can only remove what a pixel has: on a surface the shade pass already
       pushed to near black (a shadowed black object) it removes almost nothing and the line vanishes
       exactly where the drawing needs it most. Past this floor the ink stops subtracting and reflects
       instead — a dark line on a dark surface becomes a lifted one — so the line is always legible.
       0 disables it, which is the old pure-multiply behaviour. */
    float ink_min_contrast;
    /* One byte per pixel: 1 where the ink pass drew. The pass already makes this decision; publishing
       it lets a test (or a compositor) measure the line it actually painted instead of re-deriving
       the rule, which is how a detection change silently moves the pixels a test believes it is
       looking at. NULL is fine — the pass only fills it when it exists. */
    uint8_t *inkm;
    /* Optional high-precision output. `shade_pass` computes radiance in float and then throws it away in `to8`;
       when this buffer exists it keeps the value instead, display-referred (sRGB-encoded, 0..1) so it is exactly the
       number eight bits truncated. NULL means nobody asked, and nothing else in the pipeline changes. Note it holds
       only what the shade pass wrote: unlit and ink draws afterwards touch `rgb` alone. */
    float *hdr;
    /* deferred G-buffer: albedo, normal, world position. Only allocated when deferred is on. */
    uint8_t *alb;
    uint16_t *gnrm;     /* f16 cells (wu_f16.h): half the shade-pass traffic */
    float *gwp;
    /* Emissive: what the surface gives off by itself, in linear floats per pixel. Not part of albedo because
       albedo is multiplied by light and this must not be — a lit sign reads black at night, and a self-lit sign
       has to read at 4.0 linear so the tonemap shoulder and the bloom can see it. NULL until something glows. */
    float *emis;
    /* DEPTH OF THE NEAREST EMITTER AT THIS PIXEL, and why it has to exist. An emitter writes no depth (an emitter is not a
       surface) and is added to f->emis during the set pass; the cast is drawn AFTER the set. So the emitter's depth test can
       only see geometry that existed when it was drawn, and the glow of a sign behind an actor was composited over the actor
       -- "THE ROOM" lettering painted across his chest. Storing the emitter's own z lets the composite re-test against the
       FINAL depth buffer. 0 means no emitter here. */
    float *emis_z;
    int deferred;
    /* Alpha test: a fragment is discarded when its quad's alpha is below this. 0 disables cutting, which
       is the default — a renderer that silently drops geometry at alpha 0 is worse than one that draws it. */
    int alpha_ref;
    long fragments;      /* fragments that passed the depth test, for overdraw reporting */
    long tris_drawn, tris_culled;
    /* row band [y0,y1). Threads share the pixel buffers but never touch each other's rows, which is
       why the parallel image is bit-identical to the serial one instead of merely similar. */
    int y0, y1;
} Frame;

void frame_clear(Frame *, uint8_t , uint8_t , uint8_t);
int band_y0(const Frame *);
int band_y1(const Frame *);
int frame_alloc(Frame *, int , int , int);
void frame_release(Frame *);

#endif /* WU_WU_FRAME_H */
