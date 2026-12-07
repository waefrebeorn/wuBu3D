#include <stdio.h>
#include <stdlib.h>
/* film_light — see film_light.h for why this is its own module. */
#include "film_light.h"
#include "film_sets.h"        /* film_post_state/film_post_at: where the woods lamp stands, asked by the rig */
#include "../src/wu_glow.h"     /* glow_clear: the clear and the glow buffer are cleared together */

/* Shared night-city rig constants (values unchanged): the sodium lamp colour used by the
   woods post light and both city street lamps, and the moon/sun key position+strength
   shared by the city night and day branches. */
#define LIGHT_SODIUM_R  1.00f
#define LIGHT_SODIUM_G  0.64f
#define LIGHT_SODIUM_B  0.30f
#define LIGHT_MOON_POS  v3(-5.0f, 8.0f, 1.5f)
#define LIGHT_MOON_STR  1.45f


static WuRig *light_build_inner(Frame *f, const Cam *cam, const FilmLightReq *r)
{
    (void)cam;   /* the interior rig is placed in shot space; only the exterior's sun needs the eye */
    if (!f || !r) return NULL;
    WuRig *rig = rig_new(4);
    if (!rig) return NULL;
    /* Clear the directional flags before any branch. film_light_after marks light 0 DIRECTIONAL for the daylight
       woods, whose intensity is then a radiance (~1.15) instead of the preset's distance-pre-multiplied key
       (~67 at 11 m). The flag lives in the frame, and nothing reset it when the next shot was an interior — so
       the room was lit by "a directional light at 67" and every frame after the woods went white. A one-frame
       render never saw it, because a throwaway process starts with the flag at zero. */
    for (int i = 0; i < 8; ++i) f->ldir[i] = 0;

    if (r->set == WU_SET_WOODS && r->night) {
        /* NIGHT, from reference 12: the night there is not a darker day, it is warm pools inside a blue-grey field with the
           sky only a shade above the ground. Low ambient does most of it; the torches are small, warm and close. */
        frame_clear(f, 40, 50, 72);   /* the reference night sky is a visible blue-grey, not black */
        glow_clear(f);
        rig_three_point(rig, v3(2.0f, 7.0f, -2.0f), 9.0f, 0.40f,
                        v3(0.45f, 0.55f, 0.85f),    /* moonlight, cold and dim */
                        v3(0.30f, 0.36f, 0.55f),
                        v3(0.20f, 0.24f, 0.40f));
        /* three torches along the ground: warm, close, and the falloff is what makes the pools read as pools */
        /* The near torch sits close to the subject, not off in the corner: in the reference every figure catches warm light on
           one side, and an ambient-lit character at night reads as a cut-out. */
        rig_add(rig, v3(-2.20f, 1.25f, -1.00f), 5.0f, v3(1.00f, 0.62f, 0.26f));   /* at 1.35 m and strength 9 he was spotlit */
        rig_add(rig, v3(2.9f, 1.20f, -5.2f), 11.0f, v3(1.00f, 0.58f, 0.22f));
        rig_add(rig, v3(-1.4f, 1.10f, -9.0f), 9.0f, v3(1.00f, 0.55f, 0.20f));
        /* THE POST IS A LIGHT, NOT A PROP. When the set has one standing, its head is what makes the pool under it --
           otherwise the film shows a glowing box on a pole with a torch-lit puddle three metres away, which is exactly
           the "emissive prop" defect that made the night street unreadable before its lamps were made real. */
        { const int ps = film_post_state();
          if (ps) {
              float pa[3]; film_post_at(pa);
              rig_add(rig, v3(pa[0], pa[1], pa[2]), (ps >= 3 ? 22.0f : (ps == 2 ? 15.0f : 8.0f)),
                      v3(LIGHT_SODIUM_R, LIGHT_SODIUM_G, LIGHT_SODIUM_B));
          } }
        /* Haze slightly lighter than the sky, and a touch denser. At 0.09/0.12/0.20 the fog was DARKER than the trunks it was
           supposed to separate, so the mid-ground collapsed into one mass; distance has to read as lighter than the thing in
           front of it for the eye to order the depth. */
        f->fogd = 0.055f; f->fogh = 0.04f; f->fogc = v3(0.20f, 0.24f, 0.36f);
        f->amb_sky    = v3(0.30f, 0.37f, 0.54f);   /* a little more skylight, so a trunk side facing away is dark, not black */
        f->amb_ground = v3(0.22f, 0.16f, 0.11f);
        f->shadow_floor = 0.35f;   /* at night an occluded surface really is dark, but the sky still fills it */
        return rig;
    }

    if (r->set == WU_SET_RAIL) {
        /* DUSK. A signal only matters when it is the brightest thing in the frame, so the key is a low warm sun
           behind the mast, the ambient is blue and thin, and the fog does the rest. */
        frame_clear(f, 32, 36, 54);
        glow_clear(f);
        rig_three_point(rig, v3(-6.0f, 4.2f, -5.0f), 5.2f, 2.6f,
                        v3(1.00f, 0.70f, 0.42f),
                        v3(0.44f, 0.52f, 0.82f),
                        v3(0.90f, 0.62f, 0.40f));
        /* FACE FILL AT DUSK. The dusk key is low and BEHIND the mast - that is what makes the signal the brightest thing
           in frame - so a character standing at the platform with his face to the lens is backlit and reads as a dark
           shape. A weak cool source on the lens side keeps the silhouette and gives the eye and mouth something to catch.
           The city night branch got this first and the rail set, which is where the film's last beat plays, did not. */
        rig_add(rig, v3(-1.70f, 1.85f, 0.40f), 3.20f, v3(0.60f, 0.66f, 0.88f));
        rig_add(rig, v3(0.0f, 0.2f, 3.0f), 6.0f, v3(0.16f, 0.18f, 0.26f));
        /* PLATFORM PRACTICALS. Furniture that receives no light reads as a silhouette, and a
           furnished frame of black shapes is no better than an empty one. Two lamps with visible
           fixtures sit where a station would hang them -- one under the shelter canopy over the
           bench, one on a standard by the timetable -- so the props are lit by something the
           audience can see. */
        rig_add(rig, v3(-3.85f, 2.45f, -1.55f), 7.0f, v3(1.00f, 0.74f, 0.44f));
        /* 6.0 -> 9.5. This is the standard lamp beside the timetable, and it is the only practical within 3 m of the standing
           mark, so it is what separates the cast from the ballast. Measured with it at 6.0: cast head mean (87,74,82) against
           a platform at (63,64,82) -- 24 levels, which at phone size is a silhouette. */
        rig_add(rig, v3(2.60f, 2.72f, 1.60f), 9.5f, v3(1.00f, 0.78f, 0.50f));
        f->fogd = 0.030f; f->fogh = 0.30f; f->fogc = v3(0.30f, 0.31f, 0.42f);
        f->amb_sky    = v3(0.19f, 0.22f, 0.32f);
        f->amb_ground = v3(0.13f, 0.13f, 0.14f);
        f->shadow_floor = 0.25f;
        return rig;
    }

    if (r->set == WU_SET_CITY && r->night) {
        /* NIGHT ON MAIN STREET. The city branch below is a daylight rig and it never looked at the hour, so a night shot
           got a sunlit street under a bright blue clear and only the palette changed -- "night mode in a video game", which
           is what the man said. Night here is: a near-black blue clear, a weak cool moon key, almost no sky fill, and the
           street's own lamps doing the work of lighting it. */
        frame_clear(f, 30, 38, 58);      /* the reference night sky is a visible blue-grey, not black: at 9/12/22 the
                                            street read as a void with a face floating in it */
        glow_clear(f);
        /* MEASURED, THEN RAISED. The night street as tuned measured 10-26 mean luma across the fifteen night shots of
           a finished film -- the genre's own band is 75-136, and a phone at arm's length in a lit room cannot read 15.
           The moon was doing 0.34 of the key's work and the two street lamps were EMISSIVE PROPS, i.e. geometry that
           glows without lighting anything, so the pavement they stand on got nothing from them. The lamps are lights now
           (the crosswalk beacons stand at x +-3.60, z -1.70, globes at 2.32 m) and the moon is up to 0.62. */
        rig_three_point(rig, LIGHT_MOON_POS, LIGHT_MOON_STR, 0.78f,
                        v3(0.62f, 0.70f, 0.98f),    /* moon */
                        v3(0.34f, 0.42f, 0.68f),    /* sky */
                        v3(0.56f, 0.64f, 0.88f));   /* rim from the sky */
        rig_add(rig, v3(0.0f, -0.5f, -3.0f), 1.60f, v3(0.24f, 0.25f, 0.30f));   /* cold asphalt bounce */
        /* the two street lamps, as lights: warm sodium, close enough to the pavement to pool */
        rig_add(rig, v3(-3.60f, 2.32f, -1.70f), 11.0f, v3(LIGHT_SODIUM_R, LIGHT_SODIUM_G, LIGHT_SODIUM_B));
        rig_add(rig, v3( 3.60f, 2.32f, -1.70f), 11.0f, v3(LIGHT_SODIUM_R, LIGHT_SODIUM_G, LIGHT_SODIUM_B));
        /* FACE FILL. The moon is high and behind the street and the two sodium lamps pool on the pavement, so a face
           turned toward the lens was lit by nothing at all - two people talking in darkness in the night beat. A weak
           cool source just above the camera gives every face that looks at the audience a readable eye and mouth without
           turning the night into a day: this is the fill a real exterior night unit puts on the lens side. */
        rig_add(rig, v3(0.0f, 1.90f, -2.40f), 2.40f, v3(0.52f, 0.58f, 0.80f));
        f->fogd = 0.004f; f->fogh = 0.05f; f->fogc = v3(0.09f, 0.11f, 0.18f);
        f->amb_sky      = v3(0.38f, 0.42f, 0.56f);
        f->amb_ground   = v3(0.26f, 0.26f, 0.31f);
        f->shadow_floor = 0.35f;
        return rig;
    }

    if (r->set == WU_SET_CITY) {
        /* DAYLIGHT, NEUTRAL. The woodland's daylight is tuned for green: a grass bounce and a canopy. A street is
           asphalt, concrete and glass, so the bounce is grey, the sky is paler and the haze is the colour of distance
           rather than of leaves. Same sun, different world. */
        frame_clear(f, 150, 178, 212);
        glow_clear(f);
        /* Fill and haze CUT hard. With a 2.4 fill and sky-coloured haze, asphalt (albedo 0.12) measured 157,176,199 —
           within a few counts of the clear colour, so the road was indistinguishable from sky and every frame read as an
           empty pale field even though 9 of 12 road strips were writing pixels. It was never missing geometry. */
        rig_three_point(rig, LIGHT_MOON_POS, LIGHT_MOON_STR, 0.95f,
                        v3(1.00f, 0.97f, 0.90f),
                        v3(0.66f, 0.74f, 0.94f),
                        v3(0.94f, 0.92f, 0.86f));
        rig_add(rig, v3(0.0f, -0.5f, -3.0f), 1.60f, v3(0.34f, 0.35f, 0.38f));   /* asphalt bounce */
        f->fogd = 0.003f; f->fogh = 0.03f; f->fogc = v3(0.26f, 0.30f, 0.38f);
        /* amb_ground was assigned TWICE — 0.52 here and 0.10 from an older line below — so every tuning pass that
           raised it did nothing, and upward faces stayed 5x brighter than front faces (the bright bar along every
           top edge). One assignment. */
        f->amb_sky      = v3(0.58f, 0.60f, 0.64f);
        f->amb_ground   = v3(0.46f, 0.45f, 0.42f);
        f->shadow_floor = 0.42f;
        return rig;
    }

    if (r->set == WU_SET_WOODS) {
        /* DAYLIGHT. The room's rig is a dim key plus a grey bounce, which is right for an interior and makes a woodland
           read as night. An exterior gets a sky colour and a sun. Sky is the clear colour: there is no skybox yet, and a
           bright clear beats a black one. */
        frame_clear(f, 128, 158, 196);
        glow_clear(f);
        /* rig_add's falloff is 1/(1+d^2) un-normalised — a light 11 m up at strength 2.2 contributes 0.018 — so the sun is
           the preset's key, which normalises at its working distance. */
        rig_three_point(rig, v3(3.0f, 7.5f, -3.5f), 9.0f, 1.15f,
                        v3(1.00f, 0.96f, 0.86f),    /* sunlit */
                        v3(0.72f, 0.82f, 1.00f),    /* sky fill */
                        v3(0.90f, 0.88f, 0.80f));
        /* GROUND BOUNCE: below the canopy and above the ground. The ground is not in the shadow map, so this reaches the
           leaf undersides, which is what happens outdoors. */
        rig_add(rig, v3(0.0f, -0.6f, -2.5f), 9.0f, v3(0.42f, 0.60f, 0.38f));
        f->fogd = 0.030f; f->fogh = 0.06f; f->fogc = v3(0.55f, 0.66f, 0.80f);   /* daylight haze */
        /* Sunlit day under a blue sky over green grass: upward faces see the sky, downward faces the ground. */
        f->amb_sky    = v3(0.30f, 0.36f, 0.46f);
        f->shadow_floor = 0.45f;   /* 0.35 read as a hole, 0.55 washed the character's own shadow out entirely */
        f->amb_ground = v3(0.34f, 0.42f, 0.26f);
        return rig;
    }

    /* INTERIOR. The background, ambient and fog belong here rather than beside the timeline: they were set once for every
       set, which silently overwrote the woodland's daylight haze with the room's near-black fog after the exterior branch
       had already chosen its own. A set's atmosphere is a property of the set's lighting. */
    frame_clear(f, 34, 38, 46);
    glow_clear(f);
    /* AN INTERIOR IS LIT BY ITS LAMP, NOT BY THE SKY. Every ambient here used to be the frame's default, so all four
       walls received the same flat blue-grey light no matter where the key was: the room read as a purple box, the rug
       and the door dissolved into the wall behind them, and the actor had no separation from either. The ambient is now
       the BOUNCE off the floor -- dim, warm, brighter below than above -- and the fog is dense enough to separate the
       back wall from the actor standing in front of it. */
    f->amb_sky    = v3(0.15f, 0.16f, 0.25f);
    f->amb_ground = v3(0.27f, 0.21f, 0.16f);
    f->fogd = 0.055f; f->fogh = 0.16f; f->fogc = v3(0.09f, 0.09f, 0.14f);
    /* rig_three_point pre-multiplies the falloff, so strength means the same thing at any working distance. The key sits
       far away (14 m) because inverse-square wins over any normalisation at the subject: a 7 m key left the near floor a
       metre from the source, blown to white. */
    rig_three_point(rig, v3(0.0f, 0.9f, -1.0f), r->dist, r->strength * r->key_gain,
                    v3(r->key[0], r->key[1], r->key[2]),
                    v3(r->fill[0], r->fill[1], r->fill[2]),
                    v3(r->rim[0], r->rim[1], r->rim[2]));
    /* a caller that stages its own key: rebuilt, not moved, because rig_three_point also aims the fill and rim
       relative to the subject and only the key's position is the caller's business */
    if (r->key_pos[0] != 0.0f || r->key_pos[1] != 0.0f || r->key_pos[2] != 0.0f) {
        rig_free(rig);
        rig = rig_new(4);
        if (!rig) return NULL;
        rig_three_point(rig, v3(r->key_pos[0], r->key_pos[1], r->key_pos[2]), r->dist, r->strength * r->key_gain,
                        v3(r->key[0], r->key[1], r->key[2]),
                        v3(r->fill[0], r->fill[1], r->fill[2]),
                        v3(r->rim[0], r->rim[1], r->rim[2]));
    }
    /* A bounce light: the ceiling measured 15/255 (a black lid) because a point key lights the floor and nothing else and
       there is no global illumination. Dim, warm and low, scaled up with distance so the relative falloff across the floor
       flattens while the level stays — the standard reason photographers use big far sources. */
    (void)rig_add(rig, v3(0.0f, r->bounce_y, -2.0f), r->bounce, v3(0.62f, 0.60f, 0.64f));
    return rig;
}

/* THE SET'S AMBIENT FOLLOWS THE SKY WHEN THE DOCUMENT SAYS SO. Preserves the ambient's own level and takes the sky's
   hue: a red sky at dusk must not also make the walls brighter, only redder. */
static void amb_follow_sky(Frame *f, const FilmSky *sk)
{
    if (!f || !sk || !sk->amb_from_sky) return;
    const float m = (sk->horizon[0] + sk->horizon[1] + sk->horizon[2]) / 3.0f;
    if (m < 1.0f) return;                       /* no usable hue: leave the set alone */
    const float kx = sk->horizon[0] / m, ky = sk->horizon[1] / m, kz = sk->horizon[2] / m;
    f->amb_sky = v3(f->amb_sky.x * kx, f->amb_sky.y * ky, f->amb_sky.z * kz);
}

WuRig *film_light_build(Frame *f, const Cam *cam, const FilmLightReq *r)
{
    if (getenv("WU_RIGDBG")) fprintf(stderr, "rig set %d night %d\n", (int)r->set, (int)r->night);
    WuRig *rig = light_build_inner(f, cam, r);
    if (r) amb_follow_sky(f, r->sky);
    return rig;
}

void film_underwater(Frame *f, float amt)
{
    if (!f || amt <= 0.0f) return;
    if (amt > 1.0f) amt = 1.0f;
    f->fogd = f->fogd + (0.16f - f->fogd) * amt;
    f->fogh = f->fogh * (1.0f - 0.85f * amt);
    f->fogc.x += (0.10f - f->fogc.x) * amt;
    f->fogc.y += (0.32f - f->fogc.y) * amt;
    f->fogc.z += (0.34f - f->fogc.z) * amt;
    f->absorb = v3(0.13f * amt, 0.05f * amt, 0.02f * amt);
}

void film_light_after(Frame *f, const Cam *cam, int set, int night)
{
    if (getenv("WU_RIGDBG")) fprintf(stderr, "after set %d night %d shadow_floor %.2f\n", set, night, (double)f->shadow_floor);
    if (!f || (set != WU_SET_WOODS && set != WU_SET_CITY)) return;
    if (night) return;        /* the night rig is a moon and torches; there is no directional sun to mark */
    /* Light 0 is the sun: directional, so the treeline is lit by the same sun as the foreground instead of 1/(1+d^2) of
       it. Its intensity is a RADIANCE — the preset's value is gain*(1+d^2) (~213 at 9 m) because the shader was going to
       divide it back down, and marking the light directional removes that division, so the value is replaced, not
       inherited. Inheriting it blew the frame to white. */
    f->ldir[0]  = 1;
    f->lint[0]  = 1.15f;
    f->lcol[0]  = v3(1.00f, 0.96f, 0.86f);
    /* Over the camera's shoulder and high: behind the subject, his front is lit only by sky ambient and reads grey. */
    /* 34/64/26 rather than 16/84/30: at 80 degrees of elevation the shadows fell almost straight down and hid under the
       thing casting them, which is why the character looked pasted on. This is a ~62 degree sun and reads as afternoon. */
    /* Side-on rather than over the camera's shoulder. At +z the sun sat between the camera and the subject, so every shadow
       was thrown AWAY from the lens and the character looked unattached to the ground; a side sun puts the shadow across
       the frame where the viewer can see it, and still rakes the face rather than backlighting it. */
    /* From camera-LEFT. On the right, every shadow fell away from the lens and to the left of its caster where the subject's
       own body hid it; from the left the shadows cross the frame in front of the subject and he reads as standing on the
       ground. The trunk shadows landing across the grass are the same light doing its job. */
    f->lights[0] = vadd(cam->eye, v3(-46.0f, 52.0f, 18.0f));
    if (set == WU_SET_CITY) {
        /* the street's sun is higher and further left: a city canyon throws the shadow of a tower across the road,
           and at 45 degrees the car and the stand sat in one flat pool of light */
        /* 1.12, from 0.95: the street was lit at the same radiance as the interior rig and every surface sat in the middle
           of its range -- pavement, facade and shirt all within a few percent of each other, which is what "flat" means. A
           sun 18% hotter against the same sky ambient gives the ground a key and the shadow sides a reason to be dark. */
        f->lint[0] = 1.12f;
        f->lights[0] = vadd(cam->eye, v3(-30.0f, 62.0f, 14.0f));
    }
}

int film_light_sky(const FilmShot *shot, Sky *out)
{
    if (!shot || !out) return 0;
    return sky_from_film(&shot->sky, out);
}

int film_light_dof(const FilmShot *shot, DofParams *out)
{
    if (!shot || !out) return 0;
    const FilmDof *d = &shot->dof;
    /* A partial record is refused rather than repaired, and the record is asked with its own predicate so the answer
       cannot differ between here and the suite. The one number that IS clamped is `levels`, because 0..3 all name a
       real ladder and no caller should have to know the pass's ceiling. */
    if (!film_dof_ready(d)) return 0;
    int levels = d->levels < 1 ? 1 : (d->levels > WU_DOF_LEVELS ? WU_DOF_LEVELS : d->levels);
    out->focus_z = d->focus_z;
    out->band = d->band;
    out->max_radius = d->max_radius;
    out->levels = levels;
    return 1;
}

/* ONE SUN PER WORLD. The shot table carries light_strength and light_dist per shot, and on the street they drift:
   0.42/14, 0.50/12, 0.55/11, 0.52/12, 0.55/11 ... 0.40/9. Every one of those is the same afternoon on the same street, so
   every cut changed the sun -- which is exactly the "odd lighting" a viewer notices without being able to name it. A world
   has one sun; a shot only chooses where to point the camera at it. Interior sets keep their own values, because a room
   really does light differently from a street. */
float film_world_light_strength(int set, int night, float authored)
{
    if (set != 1) return authored;          /* interiors and other worlds author their own */
    return night ? 0.42f : 0.52f;
}

float film_world_light_dist(int set, int night, float authored)
{
    if (set != 1) return authored;
    return night ? 14.0f : 12.0f;
}
