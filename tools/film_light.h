/* film_light — what a set is LIT BY, split out of film_cut.

   film_cut had become the timeline, the set, the light rig, the post chain and the encoder in one function, and the
   lighting was the part with the most history: six hand-tuned numbers, a bounce light added to fill a black ceiling, a
   daylight branch that replaced the whole rig, and a directional-sun fixup that has to run *after* the rig is applied.

   The seam is honest because the two halves ask different questions. film_cut knows the TIMELINE — which shot, what time,
   how long. film_light knows what a SET is lit by: an interior is a three-point key plus a bounce off the floor; an
   exterior is a sun, a sky and green bounce off the grass. A caller that wants a new set's lighting does not touch the
   timeline, and a caller that changes the cut does not touch a light.

   Self-contained: pulls in the frame, the camera, the rig and the film's set enum, and nothing else. */
#ifndef FILM_LIGHT_H
#define FILM_LIGHT_H

#include "../src/wu_frame.h"
#include "../src/wu_camera.h"
#include "../src/wu_light.h"
#include "../src/wu_film.h"
#include "../src/wu_dof.h"
#include "../src/wu_sky.h"      /* Sky: the backdrop a shot's record carries, converted here */

/* Everything the interior rig needs, as data rather than eight positional arguments. The per-shot values come from the
   reference profile (film_shot_light); the art direction (key_gain, bounce) comes from the caller's options. */
typedef struct {
    int   set;              /* WU_SET_*: the interior and the exterior are lit differently */
    int   night;            /* exterior at night: warm pools inside a blue-grey field (REF12_STUDY.md rule 2) */
    float strength;         /* key strength before the preset's gain */
    float dist;             /* working distance the preset normalises at */
    float key_gain;
    float bounce;
    float bounce_y;
    float key[3], fill[3], rim[3];
    /* Where the key sits. Zero means the room's own working position, which is what every earlier film used;
       a two-hander stages its key per shot, in front of the actor who is talking, because a key at waist height
       between two people lights the floor and leaves both faces in shadow. */
    float key_pos[3];
    /* The shot's sky, when the document asked its light to follow it. NULL is the old behaviour exactly. */
    const FilmSky *sky;
} FilmLightReq;

/* Builds a rig for the set, clears the frame to the set's sky/background, and sets the set's ambient and fog. Returns a
   rig the CALLER owns (rig_free), or NULL. */
WuRig *film_light_build(Frame *f, const Cam *cam, const FilmLightReq *r);

/* ONE SUN PER WORLD. A street's shot table drifts its exposure from cut to cut (0.42/14, 0.50/12, 0.55/11 ... 0.40/9)
   for what is the same afternoon on the same street, so every cut changed the sun. A world has one sun; a shot chooses
   where to point the camera at it. Interior sets keep their own values, because a room really does light differently.
   Moved out of toon.c so the rule lives with the rig it feeds; returns `authored` unchanged for every other set. */
float film_world_light_strength(int set, int night, float authored);
float film_world_light_dist(int set, int night, float authored);

/* The part that cannot happen before the rig is applied: the exterior's sun is marked directional, which means its
   intensity is a radiance rather than the preset's distance-normalised value, and its position is a direction far away. */
void film_light_after(Frame *f, const Cam *cam, int set, int night);

/* UNDERWATER (GAPS G): turn the frame's fog into a water column at amount 0..1 over whatever look
   the shot already has. Density toward ~6 m visibility, height falloff mostly off (a submerged
   column is uniform, unlike air haze), murk colour teal, and per-channel absorption (red first —
   the researched optic: far things shift colour rather than simply turning blue). */
void film_underwater(Frame *f, float amt);

/* The shot's backdrop, in the form `sky_apply` wants. Returns 0 when the shot has none (the field is zero, or its
   strength is), so the render path branches on the answer instead of running a pass that cannot write.
   It lives here because a backdrop is part of what a SHOT looks like, which is film_light's question, not the
   timeline's — and putting it here is what keeps `FilmShot` a record of numbers rather than a dependency on the
   raster. */
int film_light_sky(const FilmShot *shot, Sky *out);

/* The shot's focus, in the form `dof_pass` wants. Returns 0 when the shot has none — the field is off, or one of its
   numbers is missing — so the render path branches on the answer instead of running a pass with a band of zero (which
   would divide by zero in the CoC and blur the whole frame, the most expensive possible no-op).
   It lives here beside film_light_sky for the same reason: what a shot LOOKS like is film_light's question, and keeping
   the conversion here is what lets `FilmShot` stay a record of numbers rather than a dependency on the raster. */
int film_light_dof(const FilmShot *shot, DofParams *out);

#endif
