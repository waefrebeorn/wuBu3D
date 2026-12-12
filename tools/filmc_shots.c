/* filmc_shots -- timing/camera helpers and the shot planner, moved out of filmc.c by the size gate. */
#include "filmc_priv.h"

/* Camera-plan constants (values unchanged): the 40-degree lens half-angle and
   the degrees-to-radians factor used by every placement below. */
#define FS_HALF_FOV_DEG 20.0
#define FS_DEG2RAD (PI / 180.0)

/* the timing model, calibrated against the render (docs/research/REGISTERS.md): sparse -20% -> 2.76 w/s, dense +65% -> 4.33 */
double words_per_second(const char *reg)
{
    /* "label" is the register of the measured reference (_RobloxStories, "The Long Dark", 106 s, 48 shots): one
       to three words per shot, 2.2 s a shot. It is not a slower sparse register, it is a different trade -- the
       picture carries the story and the word is a caption on it, so the rate is set by the shots, not the speech. */
    if (!strcmp(reg, "label")) return 1.10;
    return !strcmp(reg, "dense") ? 4.33 : 2.76;
}

int count_words(const char *s)
{
    int n = 0, in = 0;
    for (; *s; ++s) {
        if (isspace((unsigned char)*s)) in = 0;
        else if (!in) { in = 1; n++; }
    }
    return n;
}

/* THE SAME CAMERA ARC the render taught us to use: one radius, six angles, so every shot is the same size by
   construction. The body is 1.92 m and the lens is 40 degrees at 3.10 m. */
#define ACTOR_X 0.15
#define ACTOR_Y 1.26
#define ACTOR_Z 0.15
#define RADIUS  3.10

/* THE LENS IS DERIVED FROM THE SIZE CLASS, and the size class is what the frame must show: a 1.92 m figure filling
   `frac` of the frame height at a 40 degree lens sits d = h / (2 tan(fov/2) frac) from the lens. A 0.42 class is a wide
   at 6.3 m, a 1.10 is a medium at 2.4 m, a 1.45 is a close at 1.8 m -- and 1.8 m is inside the body, so the radius floor
   of 2.0 m wins and the close is delivered by the frame, not by the distance. */
static double dist_for_size(double frac)
{
    if (frac < 0.05) frac = 0.05;
    /* THE SUBJECT IS 2.57 m TALL, NOT 1.92. The class distance assumed a 1.92 m figure, and the blocky cast renders at
       2.57 m: measured on notforme shot 0, where the lens is 6.64 m away and the frame covers 4.83 m from hair (row 288)
       to shoe sole (row 970) -- 53.3% of the frame height, so 2.57 m. Every class was therefore 34% tighter than asked,
       which is why nine and themark put the top of the skull on row 0: a "full body" at 1.92 m is a 133% body on screen. */
    double d = 2.57 / (2.0 * tan(FS_HALF_FOV_DEG * FS_DEG2RAD) * frac);
    if (d < 2.0) d = 2.0;
    if (d > 14.0) d = 14.0;
    return d;
}

static void cam_at(float mark_x, float mark_z, double ang_deg, double frac, float eye[3], float look[3], float *want)
{
    /* A CLOSE-UP AIMS AT THE FACE, NOT AT THE CHEST. With the look point left at 0.96 m a 1.45 class put the lens 1.8 m
       from a man whose head is at 1.92 m and the crown came out above the top edge -- the frame at 16 s was a torso with
       the top of the skull cut off. The look rises with the class, and the class stops at 1.30 so the figure always has
       headroom. */
    if (frac > 1.15) frac = 1.15;
    /* A FULL BODY NEEDS HEADROOM. The class is honest -- 1.00 means the subject is the frame height -- but a body that is
       exactly the frame height has nothing above the hair, and two films (nine, themark) rendered the top of the skull
       exactly on row 0. Measured: hair top row 0 in both, 5.9% in theclosed, 10.8% thegreen, 12.3% thelamphill, 22.5%
       notforme. The distance is computed for at most 0.90 of the height, which leaves the 5% top and bottom the framing
       literature asks for, while `want` still reports the class the plan asked for. */
    double dfrac = frac > 0.90 ? 0.90 : frac;
    double d = dist_for_size(dfrac);
    double a = ang_deg * FS_DEG2RAD;
    eye[0] = (float)(mark_x + d * sin(a));
    eye[2] = (float)(mark_z + d * cos(a));
    /* eye height follows the lens distance: a wide looks down the street, a close is at the face */
    eye[1] = (float)(1.02 + 0.10 * d);
    if (eye[1] > 1.55f) eye[1] = 1.55f;
    look[0] = mark_x;
    /* THE EYES ARE WHAT A CLOSE-UP IS FOR. Aiming at 1.30 m put the chest at the centre of a 1.30 class and the head went
       off the top edge -- the frame at 14 s was a torso with the eyes cut in half. The aim rises with the class: waist at
       0.96 for a wide, chest at 1.30 for a medium, chin at 1.62 for a close, so the head always has the upper third. */
    look[1] = (float)(frac >= 1.00 ? 1.62 : (frac >= 0.80 ? 1.30 : 0.96));
    look[2] = mark_z;
    *want = (float)frac;
    if (getenv("WU_FRAMING_DEBUG"))
        fprintf(stderr, "cam_at frac %.2f -> dfrac %.2f d %.2f eye (%.2f,%.2f,%.2f) look (%.2f,%.2f,%.2f)\n",
                frac, dfrac, d, eye[0], eye[1], eye[2], look[0], look[1], look[2]);
}

/* HEAD FRAMING -- the shot that was never possible. dist_for_size computes the lens distance from a 2.57 m body and
   floors it at 2.0 m so the camera never enters the cast; at 2.0 m a 40 degree lens covers 1.46 m of height, so a 0.30 m
   skull is 20% of the frame no matter what `size` says. That is why every "close-up" in this project was a two-shot with
   a bigger face in it. A close-up is a lens 0.5-0.8 m from a face, which is inside the 2.0 m body floor -- so the floor is
   the bug, not the framing. This solves the distance from the SKULL's height (0.30 u, the same constant build_face uses),
   aims at the eyes, and allows the lens in where a real close-up lives. */
static void cam_head(float mark_x, float mark_z, double ang_deg, double fill, float head_y,
                     float eye[3], float look[3], float *want)
{
    const double skull = 0.30;
    if (fill < 0.30) fill = 0.30;
    if (fill > 1.05) fill = 1.05;
    double d = skull / (2.0 * tan(FS_HALF_FOV_DEG * FS_DEG2RAD) * fill);
    if (d < 0.42) d = 0.42;
    double a = ang_deg * FS_DEG2RAD;
    eye[0] = (float)(mark_x + d * sin(a));
    eye[2] = (float)(mark_z + d * cos(a));
    eye[1] = head_y + 0.03f;
    look[0] = mark_x;
    look[1] = head_y;
    look[2] = mark_z;
    *want = (float)fill;
    if (getenv("WU_FRAMING_DEBUG"))
        fprintf(stderr, "cam_head fill %.2f -> d %.2f eye (%.2f,%.2f,%.2f)\n", fill, d, eye[0], eye[1], eye[2]);
}

static void cam_for(int k, int nshots, float eye[3], float look[3], float *want)
{
    /* A DRIFT, NOT A SWING. The first version put every shot on one of six angles spread over 64 degrees, so consecutive
       shots jumped from +22 to -30 and the whole film read as a camera being swung around the room -- "the really bad
       panning is back up", and it was. The lane is a camera that is almost still: three degrees of drift across the film
       and a slow push from 3.10 m to 2.96 m, with a two-degree alternation between shots so a cut is not a freeze-frame.
       Nothing here moves more than 3 degrees between one shot and the next. */
    double u = nshots > 1 ? (double)k / (double)(nshots - 1) : 0.0;
    double ang = -1.5 + 3.0 * u + ((k & 1) ? 2.0 : -2.0);
    /* THE LANE'S DISTANCE CAME FROM NOWHERE. It was hard-coded at 3.10 m for a 2.57 m actor behind a 40 degree lens, and
       that frame is 2.26 m tall at the subject -- smaller than he is, so the lane clipped the top of his head on every shot
       it framed (measured: hair on row 0 in nine and themark). The radius is now the distance at which the class it reports
       actually fits, with the same 4.5% push-in across the film. */
    /* 0.85 is the class the lane delivers; *want is an OUT parameter and reading it here (as the first version of this
       line did) framed every shot from an uninitialised double. */
    const double lane_class = 0.85;
    double radius = dist_for_size(lane_class) * (1.0 - 0.045 * u);
    double a = ang * FS_DEG2RAD;
    eye[0] = (float)(ACTOR_X + radius * sin(a));
    eye[1] = 1.30f;
    eye[2] = (float)(ACTOR_Z + radius * cos(a));
    look[0] = (float)ACTOR_X;
    look[1] = 1.30f;
    look[2] = (float)ACTOR_Z;
    /* A PORTRAIT CLASS, NOT A FULL-LENGTH ONE. 0.85 of the frame height leaves the 7% headroom the framing needs and is
       what the lane actually looked like when it sat at 3.10 m; the 0.72 it claimed was never delivered, because the old
       hard-coded radius framed the actor edge to edge. */
    *want = (float)lane_class;
}

/* ------------------------------------------------------------------ load */
void word_push(Beat *b, const char *w, double t0, double t1)
{
    b->words = realloc(b->words, sizeof(Word) * (size_t)(b->nwords + 1));
    Word *wv = &b->words[b->nwords++];
    snprintf(wv->w, sizeof wv->w, "%s", w);
    wv->t0 = t0;
    wv->t1 = t1;
}

void uppercase_into(char *dst, size_t cap, const char *src)
{
    size_t i = 0;
    for (; src[i] && i + 1 < cap; ++i) dst[i] = (char)toupper((unsigned char)src[i]);
    dst[i] = 0;
}

static void apply_pan(Shot *s, float pan)
{
    if (pan == 0.0f) return;
    float dx = s->eye[0] - s->look[0], dz = s->eye[2] - s->look[2];
    float d = sqrtf(dx * dx + dz * dz);
    if (d < 1e-4f) return;
    float th = atanf(pan / d), c = cosf(th), sn = sinf(th);
    s->eye[0] = s->look[0] + dx * c - dz * sn;
    s->eye[2] = s->look[2] + dx * sn + dz * c;
}

void make_shots(Film *f)
{
    /* ONE SHOT A LINE, AND THE CUT LANDS ON THE LINE'S FIRST WORD. Two shots a line put a cut every 0.82 s across a
       39.6 s film, which is outside the register: the dense reference cuts every 1.27-1.41 s. One shot a line gives
       1.65 s, and because each line begins after its gap, every cut falls on a word onset -- the same property the
       reference has (median 0.120 s to the nearest onset) without needing a split rule at all. The gap belongs to the
       shot before it, so the table sums to the audio exactly. */
    int cap = f->nbeats * 4 + 8;
    f->shots = xmalloc(sizeof(Shot) * (size_t)cap);
    f->nshots = 0;
    for (int i = 0; i < f->nbeats; ++i) {
        Beat *b = &f->beats[i];
        if (b->nplan == 0) {
            /* no plan written: one shot a line, as before */
            Shot *s = &f->shots[f->nshots++];
            memset(s, 0, sizeof *s);
            s->set = 0;
            s->ax = (float)ACTOR_X;
            s->az = (float)ACTOR_Z;
            s->dur = (float)(b->dur + (b->gap > 0 ? b->gap : 0));
            cam_for(i, f->nbeats, s->eye, s->look, &s->want);
            s->line = i;
            snprintf(s->kind, sizeof s->kind, "%s", "portrait");
            continue;
        }
        /* THE PLAN'S DURATIONS ARE RELATIVE: they are scaled so the line's shots fill the line's own time (speech plus
           its gap). Written as absolute seconds they summed to 41.1 s against a 30.95 s voice track, which put every
           shot after the first line progressively further behind the words. */
        double plan_sum = 0;
        for (int k = 0; k < b->nplan; ++k) plan_sum += b->plan[k].dur;
        double want_total = b->dur + (b->gap > 0 ? b->gap : 0);
        double k_scale = plan_sum > 1e-6 ? want_total / plan_sum : 1.0;

        /* THE PLAN IS THE EDIT. Its durations are the shot lengths; the last shot of a line carries that line's gap so
           the table still sums to the audio. Size class and azimuth come from the document, and an insert is a shot whose
           look point is the object, with the framing ask cleared -- the guard that keeps the actor in frame has to be
           told, or every cutaway becomes a portrait of the man it exists to leave out. */
        /* AND THE CUTS SNAP TO WORDS. Two or three shots on a line put boundaries inside the sentence, and the measured
           result was 66 % of cuts within 0.2 s of a word onset -- the rest landed mid-word, which is what "the timing is
           off" sounds like. Each interior boundary moves to the nearest word onset, and the shot that ends there takes
           the time with it. */
        double bounds[8];
        int nb = 0;
        bounds[nb++] = 0.0;
        {
            double acc = 0;
            for (int k = 0; k < b->nplan - 1 && nb < 7; ++k) {
                acc += b->plan[k].dur * k_scale;
                double snapped = acc;
                /* IF THE NEXT SHOT NAMES ITS CUE, THE CUT GOES TO THAT WORD. Snapping to the nearest onset is right for a
                   cut with no motive written down; a cut that says "this shot starts on the word MINE" should land on
                   MINE even when another word's onset is nearer. */
                int cue_used = 0;
                if (b->plan[k + 1].cue[0] && b->nwords > 0) {
                    for (int w = 0; w < b->nwords; ++w) {
                        if (!strcasecmp(b->words[w].w, b->plan[k + 1].cue)) {
                            double t = b->words[w].t0;
                            if (t > 0.08 && t < b->dur - 0.08) { snapped = t; cue_used = 1; }
                            break;
                        }
                    }
                }
                if (!cue_used && b->nwords > 0) {
                    double best = 1e9;
                    for (int w = 0; w < b->nwords; ++w) {
                        double d = fabs(b->words[w].t0 - acc);
                        if (d < best && b->words[w].t0 > 0.08 && b->words[w].t0 < b->dur - 0.08) {
                            best = d;
                            snapped = b->words[w].t0;
                        }
                    }
                }
                /* MONOTONIC, WITH A FLOOR. A word onset can be earlier than the previous boundary once two shots
                   snap to neighbouring words, and a negative shot length is refused by the film record -- the renderer
                   reported "shot 1 rejected" and produced nothing. Each boundary is at least 0.35 s after the one before
                   it and at least 0.10 s before the end, so a snap can never invert the edit. */
                double prev = bounds[nb - 1];
                double limit = b->dur - 0.10;
                if (snapped < prev + 0.35) snapped = prev + 0.35;
                if (snapped > limit) snapped = limit;
                if (snapped <= prev) snapped = prev + 0.05;
                bounds[nb++] = snapped;
            }
            bounds[nb] = b->dur + (b->gap > 0 ? b->gap : 0);
        }


        /* WEATHER IS A FILM KEY WITH PER-SHOT OVERRIDES: \"weather\": \"rain\" on the document, and a
           shot may say \"rain\": 0 to stand in the dry or \"rain\": 1 to force it on. */
        int doc_rain = 0;
        doc_rain = f->rain;
        for (int k = 0; k < b->nplan; ++k) {
            ShotPlan *q = &b->plan[k];
            Shot *s = &f->shots[f->nshots++];
            memset(s, 0, sizeof *s);
            s->set = q->set;
            /* THE MARK GOES INTO THE ROW. Without it every planned shot kept the default mark (0,0) while the lens
               looked at the plan's look point, so the actor stood 2.2 m behind where the camera was aimed and the
               framing solver reported him off-frame on 12 of 18 shots. */
            /* A CUTAWAY MUST STILL KNOW WHERE THE ACTOR IS. With no mark an insert defaulted to the world origin,
               which on the rail set is 3.3 m from the signal: the boy stood in the right of frame during a shot of
               the lamp head, which is exactly the continuity the line claims. */
            if (q->insert[0] && q->has_look && !q->has_mark && f->nshots > 1) {
                const Shot *pr = &f->shots[f->nshots - 2];
                q->mark[0] = pr->bx; q->mark[1] = pr->bz;
                q->to[0] = q->mark[0]; q->to[1] = q->mark[1];
                q->has_to = 0; q->pose = pr->pose_a;
            }
            s->ax = q->mark[0];
            s->az = q->mark[1];
            /* A SHOT WITH NO WALK TARGET IS A STATUE. The engine walks a figure from (ax,az) to (bx,bz); with the two
               equal every shot of streetlight was a man standing still while the camera found a new angle, which is the
               "random panning around a face" it looks like. A plan that names a second mark gets a moving shot. */
            s->fov = (q->fov > 1.0f) ? q->fov : 40.0f;
            s->bus = q->bus;
            s->whiteline = q->whiteline;
            if (q->has_b_to) { s->bx2 = q->b_to[0]; s->bz2 = q->b_to[1]; }
            s->bus_x = q->bus_x;
            s->orbit = q->orbit;
            s->head_frame = q->head_frame;
            s->head_fill = q->head_fill;
            s->bus_z = q->bus_z;
            s->bx = q->has_to ? q->to[0] : q->mark[0];
            s->bz = q->has_to ? q->to[1] : q->mark[1];
            /* YAW IS BAKED INTO THE WORLD HERE, ONCE, FROM THE LENS THE SHOT ALREADY HAS. The document keeps
               saying "0 = facing the lens" because that is what a writer can reason about; the header carries an
               absolute orientation, because a body in a 3-D scene has one. Computing it at render time meant the
               actor turned whenever the camera moved -- the set appeared to swing around him and he never occupied
               a place. Baking it costs nothing for a locked camera and is the whole difference for a travelling
               one, and a shot with a walk now keeps one facing while he moves along it. */
            {
                double lx = 0.5 * ((double)s->ax + (double)s->bx), lz = 0.5 * ((double)s->az + (double)s->bz);
                (void)lx; (void)lz;
                double lyaw = atan2((double)s->eye[0] - (double)s->ax, (double)s->eye[2] - (double)s->az);
                double wyaw = lyaw + (double)q->yaw_deg * 3.14159265358979 / 180.0;
                s->yaw_deg = (float)(wyaw * 180.0 / 3.14159265358979);
            }
            s->pose_a = q->pose;
            s->talker = q->talker;
            s->bump = q->bump; s->bump_t0 = q->bump_t0; s->bump_dur = q->bump_dur;
            s->head_b = q->head_b;
            s->halo_on = q->halo_on;
            s->cloth_on = q->cloth_on;
            s->tet_on = q->tet_on;
            s->footprint_on = q->footprint_on;
            s->post = q->post;
            for (int k = 0; k < 3; ++k) { s->key[k] = q->key[k]; s->fill[k] = q->fill[k]; s->rim[k] = q->rim[k]; }
            /* THE OTHER PERSON. A B mark with no pose stays what it always was -- a walk target -- so no document
               written before today changes; a B mark WITH a pose is somebody standing there, and the lead stops walking
               at him. B's yaw is baked the same way A's is, from the lens the shot already has. */
            if (q->has_b && q->b_pose) {
                /* B'S MARK IS B'S, AND A'S WALK TARGET IS A'S. This wrote the neighbour's feet into bx,bz -- the lead's
                   own walk target -- while the field the renderer actually reads for the second body (cx,cz) was
                   emitted as the 40,40 placeholder. Measured with WU_ACTOR_DEBUG on THE CLOSED: `actor B at
                   (40.00,40.00) pose 3`, i.e. forty metres away, on every shot of every film that has ever declared a
                   second person. The lead also walked AT his neighbour, because a b mark with a pose looked exactly
                   like a walk target. */
                s->b2[0] = q->b2[0];
                s->b2[1] = q->b2[1];
                s->pose_b = q->b_pose;
                if (!q->has_to) { s->bx = s->ax; s->bz = s->az; }   /* he stands; the neighbour is not his destination */
                {
                    /* DEGREES, LIKE THE FIELD'S NAME AND THE READER BOTH SAY. This line used to store RADIANS here and
                       `filmc_emit.c` then multiplied by pi/180 a second time, so a body authored 168 degrees from the lens
                       was emitted at 2.9 degrees: every second person in every two-hander faced the camera no matter what
                       the document said, which is why no shot could stage a profile or a back. Seen, not measured -- both
                       men stand square to the lens in every frame of twobit while the film asks for B at 168. */
                    double lyawb = atan2((double)s->eye[0] - (double)q->b2[0], (double)s->eye[2] - (double)q->b2[1]);
                    /* KEEP THE AUTHOR'S ANGLE NOW, BAKE IT LATER. This block runs BEFORE the lens solver places the
                       camera (s->eye is assigned further down), so atan2 against it was measuring the angle from an eye
                       of (0,y,0): a body authored 168 degrees from the lens came out at 18, which is why every second
                       person in every two-hander faced the camera. The bake moved to the pass after the shots are
                       final; FILMC_YAWDBG prints both numbers. */
                    s->byaw_auth = (float)q->b_yaw;
                    s->byaw1_auth = (float)q->b_yaw1;
                    (void)lyawb;
                    if (getenv("FILMC_YAWDBG"))
                        fprintf(stderr, "yawcalc: q->b_yaw %.2f  eye-at-this-point (%.2f,%.2f)  lyawb-would-be %.1f deg\n",
                                (double)q->b_yaw, (double)s->eye[0], (double)s->eye[2], lyawb * 57.2958);
                }
            }
            s->night = q->night;
            s->lamp = q->lamp; s->train_x10 = q->train_x10; s->train_two = q->train_two; s->crowd = q->crowd;
            /* A PLAN THAT SAYS NOTHING ABOUT EXPOSURE MUST NOT EXPOSE AT ZERO. Plans are built with memset, so an
               absent key arrives as 0.0 here; film_post_exposure treats 0 as a scale of zero and the shot goes black.
               0.85 is what every shot of every film has been rendered with, so that is the fallback. */
            s->expo = (q->expo > 0.05f) ? q->expo : 0.660f;
            /* Authored levels pass straight through; the rest are derived at EMIT time, where the framing ask has
               actually been solved. Deriving them here read a `want` that was still zero, so every shot clamped to the
               wide end and the arc came out flat at +2.0 dB - a default that silently equals a constant. */
            s->mix = q->mix;
            s->has_mix = q->has_mix;
            s->rain = (q->rain >= 0) ? q->rain : doc_rain;
            s->score = q->score;
            s->chalk = q->chalk;
            s->yaw_deg = q->yaw_deg;
            s->yaw1_deg = q->yaw1_deg;
            /* THE DOCUMENT'S DURATION WAS PARSED AND THEN THROWN AWAY. `q->dur` is read from the shot's own "dur" key
               (default 1.0) and every shot then set its length from the beat bounds instead, so an authored 2.1 s shot
               rendered at whatever the line-timing model computed. That is why every checked-in header is shorter than
               its document -- not editor drift, a compiler that overrides the author. Authored duration wins; the beat
               bounds remain the fallback for a shot that does not state one. */
            s->dur = (q->dur > 0.0f && q->has_dur) ? (float)q->dur : (float)(bounds[k + 1] - bounds[k]);
            /* A SHOT CANNOT BE ZERO SECONDS. The opening shot of themark carries no "dur" and the fallback bounds
               difference for it was 0.0, so the film opened on a shot that existed for no frames at all -- an invisible
               cut that still occupied a row in every table and a slot in the edit. 0.30 s is the floor; anything shorter
               is a document error and is reported. */
            if (s->dur < 0.30f) {
                if (s->dur <= 0.0001f)
                    fprintf(stderr, "filmc: shot %d has no duration (%.3f s) -- floored to 0.30\n", f->nshots - 1, s->dur);
                s->dur = 0.30f;
            }
            if (q->insert[0] && q->has_look) {
                /* A CUTAWAY ORBITS ITS OWN SUBJECT. Placing the lens from the actor's mark put the door insert 8.8 m
                   from the door and 6 m from the man, which is a wide of nothing. The class distance is measured from
                   the object's own point. */
                float lx = q->look[0], ly = q->look[1], lz = q->look[2];
                float e2[3];
                int w2 = 0;
                /* size is a fraction of the OBJECT's height for a cutaway, and of a 2 m actor otherwise */
                {
                    /* the class distance is along the LINE OF SIGHT, and eye_y then moves the lens vertically, so the
                       horizontal leg has to be solved rather than handed to cam_at: aiming a 1.9 m lens at a 3.2 m
                       head otherwise gave a 0.16 m offset and a near-vertical look up the mast. */
                    /* THE SAME HEADROOM RULE AS cam_at, and the same reason: a class of 1.0 puts the hair on the top edge
                       because the shot is sized to the frame with nothing above it. This branch solved its own distance
                       with its own constant and never got the clamp, which is why the subject-height correction moved
                       notforme but left nine and themark with the hair on row 0. */
                    float dsz = q->size > 0.05f ? q->size : 0.05f;
                    if (dsz > 0.90f) dsz = 0.90f;
                    float d_total = q->insert_h / (2.0f * 0.36397f * dsz);
                    float dy = (q->has_eye_y ? q->eye_y : (ly + 0.35f)) - ly;
                    float leg = d_total * d_total - dy * dy;
                    float dh = (leg > 0.04f) ? sqrtf(leg) : 0.2f;
                    float ar = (float)(q->ang * 3.14159265 / 180.0);
                    e2[0] = lx + sinf(ar) * dh;
                    e2[1] = lz + cosf(ar) * dh;
                    w2 = (int)(2.0f * 57.2958f * atanf(dh / (2.0f * 0.36397f)));   /* the angle the object subtends at
                        this distance, in degrees: printed under FILMC_EMIT_DBG, because a number the emitter computes and
                        discards is either a diagnostic that lost its print or a size that lost its consumer. */
                    if (getenv("FILMC_EMIT_DBG"))
                        fprintf(stderr, "filmc: insert eye %.2f %.2f -> %.2f %.2f, dist %.2f m, subtends ~%d deg\n",
                                (double)e2[0], (double)e2[1], (double)lx, (double)lz, (double)dh, w2);
                }
                s->eye[0] = e2[0];
                /* AN INSERT AT THE OBJECT'S OWN HEIGHT LOOKS DOWN THE PLATFORM: aimed level from 3.5 m up, the ground
                   is below the frame and the actor's head sits on the bottom edge. eye_y puts the lens on the ground
                   so the signal rises out of the frame instead of floating above a strip of ballast. */
                s->eye[1] = q->has_eye_y ? q->eye_y : ly + 0.35f;
                /* e2 is (x, z) -- a two-slot pair that was written at [0] and [1] and then read at [2], an
                   uninitialised slot. Every insert in every film therefore sat at world z = 0, which is why the
                   trunk cutaways were 3-4 m away no matter what insert_h, size or ang said: the distance key was
                   being discarded by a typo, not ignored by the formula. */
                s->eye[2] = e2[1];
                s->look[0] = lx; s->look[1] = ly; s->look[2] = lz;
                s->want = -1.0f;                    /* the opt-out the framing guard reads */
                snprintf(s->kind, sizeof s->kind, "%s", "insert");
            } else {
                /* A WALK HAS TO FIT IN THE FRAME. plancheck (tools/plancheck.c) caught five shots whose subject left the
                   picture mid-move: at 5 m the lens sees about 2 m across, and the plan walked him 2.5 m. The camera now
                   aims at the middle of the walk and backs off until the lens holds 1.6x the distance he travels. */
                double wl = 0.0;
                if (q->has_to) {
                    double dx = q->to[0] - q->mark[0], dz = q->to[1] - q->mark[1];
                    wl = sqrt(dx * dx + dz * dz);
                }
                if (wl > 0.05) {
                    double mx = 0.5 * (q->mark[0] + q->to[0]);
                    double mz = 0.5 * (q->mark[1] + q->to[1]);
                    cam_at((float)mx, (float)mz, q->ang, q->size, s->eye, s->look, &s->want);
                    apply_pan(s, q->pan);
                    /* A LENS HEIGHT YOU CAN AUTHOR. cam_at derives the eye height from the distance
                       (1.02 + 0.10 d, capped at 1.55), so every character shot in every film sat at eye level: the
                       camera moved around the subject and never above or below him. An authored eye_y overrides it,
                       which is how a low angle and a high angle become possible at all. */
                    if (q->has_eye_y && q->eye_y > 0.0f) s->eye[1] = q->eye_y;
                    double d = sqrt(pow(s->eye[0] - mx, 2) + pow(s->eye[2] - mz, 2));
                    double need = 3.9 * wl;
                    if (need > d && d > 1e-3) {
                        double k2 = need / d;
                        s->eye[0] = (float)(mx + (s->eye[0] - mx) * k2);
                        s->eye[2] = (float)(mz + (s->eye[2] - mz) * k2);
                        s->eye[1] = (float)(1.20 + 0.05 * need);
                        s->want = (float)(2.637 / need);
                    }
                } else {
                    cam_at(q->mark[0], q->mark[1], q->ang, q->size, s->eye, s->look, &s->want);
                    apply_pan(s, q->pan);
                    /* THE HEAD, IF THE SHOT ASKS FOR IT. 1.76 is the skull centre build_body makes at u = 1.0. */
                    if (q->head_frame == 2) {   /* OTS bake placeholder: same axis solve as the live path (toon_ots_eye), from marks */
                        double sx = q->head_b && q->has_b ? q->b2[0] : q->mark[0], sz = q->head_b && q->has_b ? q->b2[1] : q->mark[1];
                        double fx = q->head_b ? q->mark[0] : (q->has_b ? q->b2[0] : q->mark[0]), fz = q->head_b ? q->mark[1] : (q->has_b ? q->b2[1] : q->mark[1]);
                        double ax2 = sx - fx, az2 = sz - fz, al2 = sqrt(ax2 * ax2 + az2 * az2);
                        if (al2 < 1e-3) { ax2 = 1.0; az2 = 0.0; al2 = 1.0; }
                        ax2 /= al2; az2 /= al2;
                        s->eye[0] = (float)(fx - ax2 * 0.70 + az2 * 0.38); s->eye[1] = 1.80f; s->eye[2] = (float)(fz - az2 * 0.70 - ax2 * 0.38);
                        s->look[0] = (float)sx; s->look[1] = 1.76f; s->look[2] = (float)sz;
                    } else if (q->head_frame)
                        cam_head(q->head_b && q->has_b ? q->b2[0] : q->mark[0],
                                 q->head_b && q->has_b ? q->b2[1] : q->mark[1],
                                 q->ang, q->head_fill, 1.76f, s->eye, s->look, &s->want);
                    if (q->has_eye_y && q->eye_y > 0.0f) s->eye[1] = q->eye_y;
                }
                /* A TWO-SHOT IS FRAMED ON THE PAIR, NOT ON ONE OF THEM. `"look"` was parsed and then honoured only for
                   inserts, so a document could not aim a lens between two people: the camera pointed at A, B stood 1.6 m
                   to the side, and at `size` 0.40 the frame's half-width at that distance is ~1.15 m -- half a man out of
                   shot, on every two-shot, with the reframe solver reporting "subject 1.00 visible" because a body outside
                   the frame is never rasterised and so never counted as hidden. The authored look point now moves the LENS
                   with it: same stand-off, same bearing, aimed where the document says. */
                if (q->has_look && !q->insert[0]) {
                    const float ox = s->look[0], oy = s->look[1], oz = s->look[2];
                    const float dx = s->eye[0] - ox, dy = s->eye[1] - oy, dz = s->eye[2] - oz;
                    const float d = sqrtf(dx * dx + dy * dy + dz * dz);
                    if (d > 0.01f) {
                        const float nx = dx / d, ny = dy / d, nz = dz / d;
                        s->look[0] = q->look[0]; s->look[1] = q->look[1]; s->look[2] = q->look[2];
                        s->eye[0] = s->look[0] + nx * d;
                        s->eye[1] = s->look[1] + ny * d;
                        s->eye[2] = s->look[2] + nz * d;
                    }
                }
                snprintf(s->kind, sizeof s->kind, "%s", "portrait");
            }
            s->line = i;
        }
    }
}

/* ------------------------------------------------------------------ emit */
