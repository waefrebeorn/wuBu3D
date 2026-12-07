/* bed_synth.c — the six-layer tension bed, C11, no dependencies.
 *
 * Build:  cc -O2 -std=c11 -o bed_synth bed_synth.c -lm
 * Run:    ./bed_synth out.wav [seconds] [duck 0|1] [solo bitmask]
 *
 * Examples:
 *     ./bed_synth bed.wav                 # 40 s, the reference length
 *     ./bed_synth bed.wav 38.81           # any film length: the whole timeline scales with it
 *     ./bed_synth bed_ducked.wav 38.81 1  # bed ducked against a stand-in narration gate
 *
 * Everything is synthesised from oscillators and noise; no samples, no interpreter.
 * See docs/research/BED_MUSIC.md for the rationale and sources.
 *
 * THIS IS THE ONLY BED GENERATOR. tools/bed_synth.py was a stopgap written while the film builder was still in Python: it
 * needed numpy for its FFT filters, took 8.8 s a film and produced a thinner bed than this one. The layers here are the
 * researched six — band-limited saws with polyBLEP, per-note panning, a pre-reveal hole, a lookahead duck.
 */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>

#define SR      48000
#define DUR     40.0
/* Shared synth constants (values unchanged): cents per octave for every detune
   conversion, and the drone layer's voice count. */
#define CENTS_PER_OCTAVE 1200.0
#define DRONE_NOTES      4
/* Score section boundaries on the 40 s reference clock (values unchanged): the reveal
   hole, the tick section start, the riser start, and the post-reveal return. */
#define BED_REVEAL_T  31.0
#define BED_TICK_T0   12.0
#define BED_RISER_T0  23.0
#define BED_RETURN_T  32.0
#define PI      3.14159265358979323846
#define TAU     (2.0 * PI)

/* EVERY EVENT IS PLACED ON A 40-SECOND REFERENCE CLOCK. K = film length / 40, and the layers read their gates in
   reference seconds, so a 24 s film gets its riser peaking on its own cut instead of at 31 s of a film that ended. */
static double K = 1.0;

/* ---------------------------------------------------------------- utils */
static double db2lin(double db) { return pow(10.0, db / 20.0); }

static uint32_t rng_state = 0x1234567u;
static double white(void)
{
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 17;
    rng_state ^= rng_state << 5;
    return ((double)(rng_state & 0xFFFFFF) / 8388608.0) - 1.0;
}

/* Paul Kellet economy pink filter: -3 dB/oct, roughly +-0.05 dB 10 Hz-20 kHz */
typedef struct { double b0,b1,b2,b3,b4,b5,b6; } Pink;
static double pink(Pink *p, double x)
{
    p->b0 = 0.99886*p->b0 + x*0.0555179;
    p->b1 = 0.99332*p->b1 + x*0.0750759;
    p->b2 = 0.96900*p->b2 + x*0.1538520;
    p->b3 = 0.86650*p->b3 + x*0.3104856;
    p->b4 = 0.55000*p->b4 + x*0.5329522;
    p->b5 = -0.7616*p->b5 - x*0.0168980;
    double out = p->b0+p->b1+p->b2+p->b3+p->b4+p->b5+p->b6 + x*0.5362;
    p->b6 = x*0.115926;
    return out * 0.11;
}

/* one-pole lowpass; a = 1 - exp(-2*pi*fc/SR) */
static double lp1_coef(double fc) { return 1.0 - exp(-TAU * fc / SR); }

/* Chamberlin state-variable filter, stable while f < ~1.0 */
typedef struct { double lp, bp; } Svf;
static void svf_set(Svf *s, double fc, double q, double *f, double *damp)
{
    if (fc > SR * 0.24) fc = SR * 0.24;
    if (fc < 10.0) fc = 10.0;
    *f = 2.0 * sin(PI * fc / SR);
    *damp = 1.0 / q;
    (void)s;
}
static double svf_bp(Svf *s, double x, double f, double damp)
{
    s->lp += f * s->bp;
    double hp = x - s->lp - damp * s->bp;
    s->bp += f * hp;
    return s->bp;
}

static double polyblep(double t, double dt)
{
    if (t < dt) { t /= dt; return t + t - t*t - 1.0; }
    if (t > 1.0 - dt) { t = (t - 1.0) / dt; return t*t + t + t + 1.0; }
    return 0.0;
}

/* band-limited saw, phase in [0,1) */
static double saw(double *phase, double freq)
{
    double dt = freq / SR;
    *phase += dt;
    if (*phase >= 1.0) *phase -= 1.0;
    return 2.0 * *phase - 1.0 - polyblep(*phase, dt);
}

/* pre-reveal hole: 1 everywhere except a 0.6 s dip around 31 s of the reference clock */
static double hole_env(double tr)
{
    double a = BED_REVEAL_T, b = 31.45, c = 31.60, d = 31.9;
    if (tr < a || tr > d) return 1.0;
    if (tr < b) { double u = (tr-a)/(b-a); return 0.5 + 0.5*cos(PI*u); }
    if (tr < c) return 0.0;
    { double u = (tr-c)/(d-c); return 0.5 - 0.5*cos(PI*u); }
}

/* raised-cosine gate in reference seconds: 0 before a, 1 by b, hold, 0 by d */
static double gate(double tr, double a, double b, double c, double d)
{
    if (tr <= a || tr >= d) return 0.0;
    if (tr < b) { double u = (tr-a)/(b-a); return 0.5 - 0.5*cos(PI*u); }
    if (tr > c) { double u = (tr-c)/(d-c); return 0.5 + 0.5*cos(PI*u); }
    return 1.0;
}

/* ---------------------------------------------------------------- state */
typedef struct {
    double drone_ph[DRONE_NOTES][2];          /* per note, two detuned saws */
    double drone_lp;
    double riser_ph[6];
    double lpz;
    Pink pinkL, pinkR;
    double airlpL, airlpR, airhpL, airhpR;
    Svf riserL, riserR;
    double tick_ph[4];
    double note_ph[5][2];
} State;

/* -------------------------------------------------------------- layers */
/* L1 SUB: E1 41.20 Hz, two sines +-4 cents, plus E2 at -9 dB. */
static void sub_layer(double t, double *l, double *r, State *s)
{
    double f = 41.20;
    double a = sin(TAU * f * exp2(4.0/CENTS_PER_OCTAVE) * t);
    double b = sin(TAU * f * exp2(-4.0/CENTS_PER_OCTAVE) * t);
    double e2 = sin(TAU * 2.0*f * t);
    double am = 1.0 + 0.12 * sin(TAU * 0.035 * t);
    double v = (0.5*(a+b) + db2lin(-9.0)*e2) * am;

    double c = lp1_coef(120.0);
    s->lpz += c * (v - s->lpz);
    v = s->lpz;

    *l += db2lin(-28.0) * v * 1.414;
    *r += db2lin(-28.0) * v * 1.414;
}

/* L2 DRONE: E minor with an F natural friction tone; two saws per note at +-7 cents, LP 620 swept +-180 Hz at 0.045 Hz. */
static const double drone_hz[DRONE_NOTES] = { 82.41, 98.00, 123.47, 87.31 };
static const double drone_gain[DRONE_NOTES] = { 1.0, 0.72, 0.55, 0.30 };
static const double drone_pan[DRONE_NOTES]  = { -0.35, 0.30, 0.45, -0.20 };

static void drone_layer(double t, double *l, double *r, State *s)
{
    double cut = 620.0 + 180.0 * sin(TAU * 0.045 * t);
    double c = lp1_coef(cut);
    double accL = 0.0, accR = 0.0;

    for (int n = 0; n < DRONE_NOTES; n++) {
        double f = drone_hz[n];
        double v = saw(&s->drone_ph[n][0], f * exp2( 7.0/CENTS_PER_OCTAVE))
                 + saw(&s->drone_ph[n][1], f * exp2(-7.0/CENTS_PER_OCTAVE));
        v *= 0.5 * drone_gain[n];

        s->drone_lp += c * (v - s->drone_lp);
        double o = s->drone_lp;

        double pan = drone_pan[n];
        accL += o * sqrt(0.5 * (1.0 - pan));
        accR += o * sqrt(0.5 * (1.0 + pan));
    }
    *l += db2lin(-20.0) * accL * 1.2;
    *r += db2lin(-20.0) * accR * 1.2;
}

/* L3 PULSE: 60 bpm lub-dub, 96 -> 44 Hz sweep in 100 ms, tau 100 ms (lub) / 85 ms (dub). */
static void thump(double tt, double gain, double tau, double *l, double *r)
{
    if (tt < 0.0 || tt > 0.6) return;
    double f = 96.0 * pow(44.0/96.0, fmin(tt/0.100, 1.0));
    double env = exp(-tt / tau) * (1.0 - exp(-tt / 0.002));
    double v = tanh(1.6 * sin(TAU * f * tt)) * env * gain;
    *l += v;
    *r += v;
}

static void pulse_layer(double t, double *l, double *r, State *s)
{
    (void)s;
    double beat = 1.0;                 /* 60 bpm */
    double phase = fmod(t, beat);
    int idx = (int)floor(t / beat);
    if (idx % 2 == 0) {
        thump(phase, db2lin(-24.0+1.5), 0.100, l, r);
    } else {
        thump(phase, db2lin(-24.0), 0.100, l, r);
    }
    thump(phase - 0.18, db2lin(-24.0-3.0), 0.085, l, r);   /* dub */
}

/* L4 TICK: four inharmonic partials from 880 Hz, 3 ms noise transient. */
static void tick_layer(double tt, double *l, double *r, State *s)
{
    if (tt < 0.0 || tt > 0.5) return;
    static const double ratio[4] = { 1.0, 1.731, 2.417, 3.171 };
    static const double decay[4] = { 0.120, 0.070, 0.048, 0.032 };
    static const double amp[4]   = { 1.00, 0.60, 0.40, 0.25 };
    double v = 0.0;
    for (int k = 0; k < 4; k++) {
        double f = 880.0 * ratio[k];
        v += amp[k] * exp(-tt/decay[k]) * sin(TAU * f * tt);
    }
    if (tt < 0.006) {
        double n = white() * exp(-tt/0.0015);
        v += 0.8 * n;
    }
    (void)s;
    *l += v; *r += v;
}

/* L5 RISER: noise band swept 250 -> 6000 Hz, u^2.2, plus an octave stack gliding +12 semitones. */
static void riser_layer(double u, double *l, double *r, State *s)
{
    if (u < 0.0 || u > 1.0) return;
    double env = pow(u, 2.2);
    double fc = 250.0 * pow(6000.0/250.0, u);
    double f, damp;
    svf_set(&s->riserL, fc, 2.5, &f, &damp);
    double nL = white(), nR = white();
    double bL = svf_bp(&s->riserL, nL, f, damp);
    double bR = svf_bp(&s->riserR, nR, f, damp);

    double stack = 0.0;
    for (int k = 0; k < 6; k++) {
        double base = 55.0 * pow(2.0, k);
        double fk = base * pow(2.0, u);
        if (fk > 8000.0) continue;
        s->riser_ph[k] += fk / SR;
        if (s->riser_ph[k] >= 1.0) s->riser_ph[k] -= 1.0;
        double x = (log2(fk) - log2(700.0)) / 2.5;
        double w = exp(-x*x);
        stack += w * sin(TAU * s->riser_ph[k]);
    }
    double top = 1.0 - fmin(fmax((u-0.85)/0.15, 0.0), 1.0);

    *l += env * (0.9*bL + 0.18*stack*top);
    *r += env * (0.9*bR + 0.18*stack*top);
}

/* L6 AIR: decorrelated pink noise, LP 1.5 kHz, HP 70 Hz, slow AM. */
static void air_layer(double t, double *l, double *r, State *s)
{
    double wl = pink(&s->pinkL, white());
    double wr = pink(&s->pinkR, white());
    double cl = lp1_coef(1500.0), ch = lp1_coef(70.0);
    s->airlpL += cl * (wl - s->airlpL);
    s->airhpL += ch * (s->airlpL - s->airhpL);
    s->airlpR += cl * (wr - s->airlpR);
    s->airhpR += ch * (s->airlpR - s->airhpR);
    double am = 1.0 + 0.10 * sin(TAU * 0.02 * t);
    *l += db2lin(-33.0) * (s->airlpL - s->airhpL) * 2.0 * am;
    *r += db2lin(-33.0) * (s->airlpR - s->airhpR) * 2.0 * am;
}

/* -------------------------------------------------------------- ducking */
static void apply_duck(double *buf, int n, const unsigned char *speech)
{
    double ca = 1.0 - exp(-1.0 / (0.025 * SR));
    double cr = 1.0 - exp(-1.0 / (0.450 * SR));
    double env = 0.0;
    int hold = 0;
    for (int i = 0; i < n; i++) {
        double target = speech[i] ? 1.0 : 0.0;
        if (speech[i]) hold = (int)(0.120 * SR);
        else if (hold > 0) { hold--; target = 1.0; }
        double c = (target > env) ? ca : cr;
        env += c * (target - env);
        double g = db2lin(-4.5 * env);
        buf[2*i]   *= g;
        buf[2*i+1] *= g;
    }
}

/* a stand-in narration gate, only used when the duck is asked for */
static void build_speech(unsigned char *sp, int n)
{
    static const double start[] = { 1.20, 5.10, 9.30, 13.40, 17.60,
                                    21.30, 24.60, 28.10, 31.90, 35.20 };
    static const double len[]   = { 2.60, 3.10, 2.80, 3.20, 2.70,
                                    2.40, 2.60, 2.70, 2.50, 2.40 };
    memset(sp, 0, (size_t)n);
    for (int k = 0; k < 10; k++) {
        int a = (int)(start[k] * K * SR), b = (int)((start[k] + len[k]) * K * SR);
        if (b > n) b = n;
        if (a > n) a = n;
        for (int i = a; i < b; i++) sp[i] = 1;
    }
}

/* ---------------------------------------------------------------- wav */
static void wav_write(const char *path, const int16_t *pcm, int frames, int ch)
{
    FILE *f = fopen(path, "wb");
    if (!f) { perror(path); exit(1); }
    uint32_t data = (uint32_t)(frames * ch * 2);
    uint32_t riff = 36 + data;
    uint16_t bits = 16, align = (uint16_t)(ch*2), fmt = 1;
    uint32_t rate = SR, byte_rate = SR * ch * 2;
    uint32_t sixteen = 16;
    fwrite("RIFF", 1, 4, f); fwrite(&riff, 4, 1, f);
    fwrite("WAVE", 1, 4, f); fwrite("fmt ", 1, 4, f);
    fwrite(&sixteen, 4, 1, f); fwrite(&fmt, 2, 1, f);
    fwrite(&ch, 2, 1, f); fwrite(&rate, 4, 1, f);
    fwrite(&byte_rate, 4, 1, f); fwrite(&align, 2, 1, f);
    fwrite(&bits, 2, 1, f); fwrite("data", 1, 4, f);
    fwrite(&data, 4, 1, f);
    fwrite(pcm, 2, (size_t)frames*ch, f);
    fclose(f);
}

/* ---------------------------------------------------------------- main */
int main(int argc, char **argv)
{
    const char *path = (argc > 1) ? argv[1] : "bed.wav";
    double seconds = (argc > 2) ? atof(argv[2]) : DUR;
    int do_duck = (argc > 3) ? atoi(argv[3]) : 0;
    int solo = (argc > 4) ? atoi(argv[4]) : 0;

    if (seconds < 4.0) seconds = 4.0;
    if (seconds > 900.0) seconds = 900.0;
    K = seconds / DUR;
    int n = (int)(seconds * SR);

    double *buf = calloc((size_t)n * 2, sizeof(double));
    if (!buf) { fprintf(stderr, "bed_synth: out of memory\n"); return 1; }
    State s; memset(&s, 0, sizeof s);
    unsigned char *speech = calloc((size_t)n, 1);
    build_speech(speech, n);

    for (int i = 0; i < n; i++) {
        double t = (double)i / SR;          /* wall clock, for the oscillators */
        double tr = (K > 1e-9) ? t / K : t; /* reference clock, for every gate */
        double l = 0.0, r = 0.0;

        /* L1 sub */
        double g1 = gate(tr, 0.0, 3.0, 36.5, 40.0) * hole_env(tr) * ((!solo || (solo&1)) ? 1.0 : 0.0);
        if (g1 > 0.0) { double sl = 0.0, sr = 0.0;
            sub_layer(t, &sl, &sr, &s); l += sl*g1; r += sr*g1; }

        /* L2 drone */
        double g2 = gate(tr, 0.5, 3.5, 36.0, 39.0) * hole_env(tr) * ((!solo || (solo&2)) ? 1.0 : 0.0);
        if (g2 > 0.0) { double dl = 0.0, dr = 0.0;
            drone_layer(t, &dl, &dr, &s); l += dl*g2; r += dr*g2; }

        /* L3 pulse: 8.0-31.0 and 32.0-36.0 of the reference clock */
        double g3 = (tr >= 8.0 && tr < BED_REVEAL_T) ? 1.0 :
                    (tr >= BED_RETURN_T && tr < 36.0) ? gate(tr, BED_RETURN_T, 32.4, 35.5, 36.0) : 0.0;
        if (solo && !(solo&4)) g3 = 0.0;
        if (tr >= BED_RETURN_T) g3 *= 1.19;               /* +1.5 dB on the return */
        if (g3 > 0.0) { double pl = 0.0, pr = 0.0;
            pulse_layer(t, &pl, &pr, &s); l += pl*g3; r += pr*g3; }

        /* L4 tick: 12.0-31.0, every 2.0 s */
        if (tr >= BED_TICK_T0 && tr < BED_REVEAL_T && (!solo || (solo&8))) {
            double tt = fmod(tr - BED_TICK_T0, 2.0);
            double pan = (((int)floor((tr-BED_TICK_T0)/2.0)) % 2) ? 0.35 : -0.35;
            double tl = 0.0, trr = 0.0;
            tick_layer(tt, &tl, &trr, &s);
            double gl = sqrt(0.5*(1.0-pan)), gr = sqrt(0.5*(1.0+pan));
            l += db2lin(-39.0) * tl * gl * 3.0;
            r += db2lin(-39.0) * trr * gr * 3.0;
        }

        /* L5 riser: 23.0-31.0 */
        if (tr >= BED_RISER_T0 && tr < BED_REVEAL_T && (!solo || (solo&16))) {
            double u = (tr - BED_RISER_T0) / 8.0;
            double rl = 0.0, rr = 0.0;
            riser_layer(u, &rl, &rr, &s);
            double cut = gate(tr, BED_RISER_T0, 23.2, 30.85, BED_REVEAL_T);
            l += rl * cut * db2lin(-12.0);
            r += rr * cut * db2lin(-12.0);
        }

        /* L6 air, always */
        { double al = 0.0, ar = 0.0;
          air_layer(t, &al, &ar, &s);
          double g6 = gate(tr, 0.0, 0.5, 39.7, 40.0) * ((!solo || (solo&32)) ? 1.0 : 0.0);
          l += al*g6; r += ar*g6; }

        buf[2*i] = l; buf[2*i+1] = r;
    }

    double sum = 0.0;
    int16_t peak = 0;
    for (int i = 0; i < n*2; i++) sum += buf[i]*buf[i];
    double rms = sqrt(sum / (n*2));
    double g = solo ? 1.0 : db2lin(-21.0) / (rms > 0 ? rms : 1.0);
    double out_rms = 0.0;
    if (do_duck) apply_duck(buf, n, speech);

    int16_t *pcm = malloc((size_t)n*2*sizeof(int16_t));
    for (int i = 0; i < n*2; i++) {
        double v = buf[i] * g;
        v = 0.891 * tanh(v / 0.891);   /* soft ceiling at -1 dBFS */
        pcm[i] = (int16_t)lrint(v * 32767.0);
        if (pcm[i] > peak) peak = pcm[i];
        out_rms += v*v;
    }
    wav_write(path, pcm, n, 2);
    printf("%s  %.2f s  %d Hz stereo  rms %.2f dBFS  peak %.2f dBFS  gain %.2f dB\n",
           path, seconds, SR,
           10.0*log10(out_rms/(n*2) + 1e-30),
           20.0*log10(peak/32767.0), 20.0*log10(g));
    free(pcm); free(buf); free(speech);
    return 0;
}
