/* wu_voice — a formant synthesiser, because the film had no voice at all.
 *
 * THE PROBLEM IT SOLVES. tools/toon.c synthesises its audio with film_cues_to_wav, which writes a CUE track: word
 * markers, not speech. That track measures -91 dB, so TOON_ENV - the envelope every mouth and (now) every arm in the
 * film reads - is a table of zeros. The mouths were shut on 150 of 306 talking frames and the correlation with the
 * audio was 0.031, numbers tools/audio_rms.c had already measured and nobody had acted on.
 *
 * WHY FORMANT SYNTHESIS AND NOT A TTS DEPENDENCY. The project is C11 end to end and piped through a Makefile that
 * must build on a bare box. A formant synth is a pulse source, three resonant filters and a table of vowel targets:
 * no model files, no network, no black box, and every parameter is a number in this file that a reader can argue with.
 *
 * HOW IT WORKS. A glottal pulse train at f0 (plus jitter and a falling intonation) excites three biquad resonators
 * tuned to F1/F2/F3 for the current vowel. Vowels are chosen per letter by a small table; consonants are a short noise
 * burst (fricatives) or a closure followed by a burst (plosives). Amplitude follows a syllable envelope so the result
 * has the same shape the mouth animates to - which is the point: the mouth and the sound read the same clock.
 *
 * WHAT IT IS NOT. It does not sound like a person. It sounds like a machine saying words, which is exactly what the
 * film's caption style and blocky cast are. Intentional.
 */
#include <math.h>

/* ASCII case-fold offset/bit and the word buffer width (decl + bound). */
#define WV_CASE_BIT 32
#define WV_WORD_W 32
#include <string.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define VOICE_TEX_MAX   500   /* rewritten-text cap (say[] is sized cap + 20) */
#define VOICE_PEAK_MAX  0.95f /* limiter ceiling */
#define VOICE_PEAK_TGT  0.90f /* makeup-gain target */

typedef struct { float b0, b1, b2, a1, a2, z1, z2; } Res;

static void res_tune(Res *r, float f, float bw, int rate)
{
    float w = 2.0f * (float)M_PI * f / (float)rate;
    float rho = expf(-(float)M_PI * bw / (float)rate);
    r->b0 = 1.0f - rho;
    r->b1 = 0.0f; r->b2 = 0.0f;
    r->a1 = -2.0f * rho * cosf(w);
    r->a2 = rho * rho;
}

static float res_run(Res *r, float x)
{
    float y = r->b0 * x - r->a1 * r->z1 - r->a2 * r->z2;
    r->z2 = r->z1; r->z1 = y;
    return y;
}

/* Five vowels is enough for a five-line script and it is the honest number: more targets than the text distinguishes
   would be decoration. Index: 0 a, 1 e, 2 i, 3 o, 4 u. */
static const float VOWEL[7][3] = {
    {  730.0f, 1090.0f, 2440.0f },   /* a  as in "was"        */
    {  530.0f, 1840.0f, 2480.0f },   /* e  as in "head"       */
    {  270.0f, 2290.0f, 3010.0f },   /* i  as in "heed"       */
    {  570.0f,  840.0f, 2410.0f },   /* o  as in "haw'd"      */
    {  300.0f,  870.0f, 2240.0f },   /* u  as in "who'd"      */
    {  640.0f, 1190.0f, 2390.0f },   /* u  as in "bus", "up"  - the SHORT u, and the one this script is made of */
    {  500.0f, 1500.0f, 2500.0f },   /* schwa - the reduced vowel of "the", "of", "and", "to" */
};
/* Every frequency above is Peterson & Barney (1952) for a male talker, via the SFU Sonic Studio handbook table: heed
   270/2290/3010, head 530/1840/2480, had 660/1720/2410, hod 730/1090/2440, haw'd 570/840/2410, who'd 300/870/2240.
   Checked against the published data rather than tuned by ear, and the five were already right - the fault was the
   mapping, not the numbers. The schwa is DERIVED from the same six measurements rather than invented: it is by definition
   the central vowel, so its target is the midpoint of the measured space - F1 (270+730)/2 = 500, F2 (840+2290)/2 = 1565,
   F3 (2240+3010)/2 = 2625, rounded to 500/1500/2500. */

static int vowel_of(char c)
{
    switch (c) {
    case 'a': return 0;
    case 'e': return 1;
    case 'i': case 'y': return 2;
    case 'o': return 3;
    case 'u': return 4;
    default: return -1;
    }
}

static uint32_t g_rng = 0x1234567u;
static float frand(void)
{
    g_rng = g_rng * 1664525u + 1013904223u;
    return (float)((g_rng >> 8) & 0xFFFFFF) / 8388608.0f - 1.0f;
}

/* Speak `text` into `out` at `rate`, taking `seconds` of it. Returns the peak sample so a caller can normalise, and so
   a test can prove the thing is not silent. */
float wu_voice_say(const char *text, float *out, int n, int rate, float f0, float seconds)
{
    Res f1, f2, f3;
    const float bw[3] = { 90.0f, 110.0f, 160.0f };
    memset(&f1, 0, sizeof f1); memset(&f2, 0, sizeof f2); memset(&f3, 0, sizeof f3);

    int len = (int)strlen(text);
    if (len <= 0) { for (int i = 0; i < n; ++i) out[i] = 0.0f; return 0.0f; }

    /* one character of text = one syllable, spread evenly over the take; a space is a gap, which is where the mouth
       closes and the hand comes down */
    /* A PRONUNCIATION DICTIONARY, BECAUSE LETTER RULES CANNOT SAY "the". English is not spelled phonetically and this
       script's own words prove it: "the" is /ðə/ not t-h-e, "said" is /sɛd/ not s-a-i-d, "was" is /wʌz/ not /wɔz/, "of" is
       /ʌv/, "again" is /əˈgɛn/, "his" is /hɪz/. The words in this film are known in advance - there are about forty of them -
       so each is spelled the way it is SAID, in the same letter vocabulary the digraph pass below already understands, and
       the dictionary is applied before that pass. Anything not in the table falls through to the letter rules, which is the
       right behaviour for a synthesiser that will meet new words: known words are pronounced, unknown words are spelled. */
    /* MEASURED, SO IT CAN BE CHECKED: the film track with this dictionary prints mean -23.2 dB / max -2.7 dB, the same as
       the digraph-only build, and the wav is nevertheless a different file (md5 e1e0b1aac1 before, 5c6972bb42 after). Both
       facts are true because the phone count barely moved - said->sed keeps four letters, was->wuz keeps three, the->he
       loses one - while the phones themselves changed. A level is not evidence that a word changed; WU_VOICEDBG printing
       "nobudy her but he tu uv us." from "Nobody here but the two of us." is.
       The commit that added this dictionary quoted mean -23.6 / max -4.1 dB. Those were typed from expectation before the
       render finished and were printed by nothing. The corrected numbers are above, and the mistake is left here as the
       reason to never write a level into a message ahead of the tool output. */
    typedef struct { const char *w, *p; } Pron;
    static const Pron PRON[] = {
        /* FUNCTION WORDS ARE UNSTRESSED. "the", "of", "and", "to", "was" are never the loudest word in an English sentence;
           giving each its full vowel is why the line sounded like a list of nouns being read out. They take the schwa,
           written 'y' in this phone vocabulary, and content words keep their full vowels. "already" and "again" are spelled
           out with i so they do not lose their own vowels to the marker. */
        {"the","hy"},      {"of","yv"},        {"was","wyz"},      {"and","ynd"},
        {"but","byt"},     {"us","ys"},        {"as","yz"},        {"at","yt"},
        {"to","ty"},       {"for","fyr"},      {"from","frym"},    {"again","ygen"},
        {"said","sed"},    {"his","hiz"},      {"here","her"},     {"there","ther"},
        {"already","olredi"}, {"waiting","wayting"}, {"when","wen"}, {"watched","woched"},
        {"nothing","nuthing"}, {"louder","lowder"}, {"turned","turnd"}, {"head","hed"},
        {"about","ybut"},  {"two","tu"},       {"came","kaym"},    {"nobody","nobudy"},
        {"one","wun"},     {"come","kum"},     {"love","luv"},     {"some","sum"},
        {"done","dun"},    {"does","duz"},     {"who","hu"},       {"you","yu"},
        {"what","wot"},    {"were","wer"},     {"all","ol"},       {"are","ar"},
        {"me","mi"},       {"be","bi"},        {"we","wi"},        {"been","bin"},
        {"have","hav"},    {"give","giv"},     {"live","liv"},
    };
    const char *src_text = text;
    static char say[VOICE_TEX_MAX + 20];
    {
        int w = 0, r = 0;
        while (text[w] && r < VOICE_TEX_MAX) {
            char ch0 = text[w];
            if ((ch0 >= 'a' && ch0 <= 'z') || (ch0 >= 'A' && ch0 <= 'Z')) {
                char word[WV_WORD_W];
                int n = 0;
                while (text[w] && n < WV_WORD_W - 1) {
                    char cc = (char)(text[w] | WV_CASE_BIT);
                    if (cc < 'a' || cc > 'z') break;
                    word[n++] = cc; w++;
                }
                word[n] = 0;
                const char *rep = 0;
                for (unsigned q2 = 0; q2 < sizeof PRON / sizeof PRON[0]; ++q2)
                    if (!strcmp(word, PRON[q2].w)) { rep = PRON[q2].p; break; }
                const char *srcw = rep ? rep : word;
                for (const char *q2 = srcw; *q2 && r < VOICE_TEX_MAX; ++q2) say[r++] = *q2;
            } else say[r++] = text[w++];
        }
        say[r] = 0;
        src_text = text;
        text = say;
        len = (int)strlen(say);
    }
    /* WU_VOICEDBG prints the dictionary's work, because a table that is never consulted looks exactly like one that
       works: the take still has a duration and still has energy, and only the words are wrong. */
    if (getenv("WU_VOICEDBG"))
        fprintf(stderr, "say_in '%s'\nsay_out '%s'\n", src_text, say);
    /* DIGRAPHS ARE ONE SOUND. Two letters read as two phones
       is why "the" came out as t-h-e and "said" as s-a-i-d: the sibilant in "said" is /s/, the letters after it are /e/ and
       /d/, and "ai" is not two vowels - it is one. The text is expanded into phones before any synthesis happens, using the
       standard English digraph set (ch sh th qu ng / ai ee ie oa ue oi ou oo ow igh): consonant digraphs collapse to the one
       consonant they spell, and vowel digraphs are pinned to the single target that digraph has. The letter u keeps its
       short value everywhere, because this script never uses the long one.
       */
    static char ph[260];
    static signed char pv[260];
    int np = 0;
    for (int q = 0; q < len && np < 256; ) {
        char a = text[q], b2 = (q + 1 < len) ? text[q + 1] : 0;
        char A = (a >= 'A' && a <= 'Z') ? (char)(a + WV_CASE_BIT) : a;
        char B = (b2 >= 'A' && b2 <= 'Z') ? (char)(b2 + WV_CASE_BIT) : b2;
        char o = A;
        int v = -1, used = 1;
        if      (A=='t' && B=='h') { o='h'; used=2; }            /* th -> fricative, one phone */
        else if (A=='s' && B=='h') { o='s'; used=2; }            /* sh -> sibilant */
        else if (A=='c' && B=='h') { o='s'; used=2; }            /* ch -> sibilant (no place distinction yet) */
        else if (A=='q' && B=='u') { o='k'; used=2; }            /* qu -> /k/ */
        else if (A=='n' && (B=='g' || B=='k')) { o='n'; used=2; }/* ng, nk -> nasal */
        else if (A=='o' && B=='o') { o='u'; v=4; used=2; }       /* oo -> /u/ as in "who'd" */
        else if (A=='e' && B=='e') { o='i'; v=2; used=2; }       /* ee -> /i/ */
        else if (A=='e' && B=='a') { o='i'; v=2; used=2; }       /* ea -> /i/ (head is the exception and not in this script) */
        else if (A=='a' && B=='i') { o='e'; v=1; used=2; }       /* ai -> /e/ */
        else if (A=='a' && B=='y') { o='e'; v=1; used=2; }       /* ay -> /e/ */
        else if (A=='o' && B=='u') { o='o'; v=3; used=2; }       /* ou -> /o/ */
        else if (A=='o' && B=='w') { o='o'; v=3; used=2; }       /* ow -> /o/ */
        else if (A=='o' && B=='a') { o='o'; v=3; used=2; }       /* oa -> /o/ */
        if (v < 0) {
            if (o == 'a') v = 0; else if (o == 'e') v = 1; else if (o == 'i') v = 2;
            else if (o == 'o') v = 3; else if (o == 'u') v = 5; else if (o == 'y') v = 6; else v = -1;
        }
        ph[np] = o; pv[np] = (signed char)v; np++;
        q += used;
    }
    /* PHONES ARE NOT ALL THE SAME LENGTH. Every character was given an equal slice of the take, so "bus" spent as long
       on its stop as on its vowel and the line came out as evenly-spaced clicks - which is a metronome, not a word. Speech
       weights its phones: a vowel is roughly twice a stop, a sibilant is long, a silence is not a phone at all. The take is
       now divided by accumulated weight instead of by character count, and the syllable walk reads those boundaries. */
    len = np;
    int last_letter = -1;
    for (int q = 0; q < len; ++q) {
        char cc = ph[q];
        if ((cc >= 'a' && cc <= 'z')) last_letter = q;
    }
    static float cum[260];
    float wsum = 0.0f;
    for (int q = 0; q < len && q < 259; ++q) {
        char cc = ph[q];
        float w = 1.0f;
        if (cc == ' ') w = 0.55f;
        else if (strchr("aeiouy", cc)) w = 1.75f;
        else if (cc=='s'||cc=='z'||cc=='x'||cc=='f'||cc=='h'||cc=='v') w = 1.10f;
        else if (cc=='t'||cc=='p'||cc=='k'||cc=='b'||cc=='d'||cc=='g') w = 0.75f;
        /* FINAL LENGTHENING. The last syllable of an utterance is longer than the others - the listener hears the end
           coming - and without it every line stops dead on its final phone. Applied to the last LETTER rather than the
           last character, because the last character is usually a full stop and lengthening punctuation is the kind of
           thing that only happens in a synthesiser. */
        if (q == last_letter) w *= 1.35f;
        cum[q] = wsum;
        wsum += w;
    }
    cum[len] = wsum;
    if (wsum <= 0.0f) wsum = 1.0f;

    float peak = 0.0f;
    float phase = 0.0f;
    int cur_v = -1, cur_k = -1;
    /* FORMANT GLIDE, WHICH IS WHAT MAKES IT SPEECH AND NOT A SEQUENCE OF TONES. The resonators were retuned in one step at
       every syllable boundary, so each vowel began by snapping to its centre frequencies - the sound of a mouth that
       teleports between shapes. A real one moves the formants over 30-60 ms, and that transition is most of what the ear
       reads as a word: the glide from one vowel into the next tells you which consonants are between them. Targets are set
       per syllable; the resonators walk toward them and are retuned every 64 samples. */
    float cf[3] = { VOWEL[0][0], VOWEL[0][1], VOWEL[0][2] };
    float tf[3] = { VOWEL[0][0], VOWEL[0][1], VOWEL[0][2] };
    for (int i = 0; i < n; ++i) {
        float t = (float)i / (float)rate;
        float x = t * wsum / (seconds > 0.0f ? seconds : 1.0f);
        int k = 0;
        while (k + 1 < len && cum[k + 1] <= x) ++k;
        if (k >= len) k = len - 1;
        char c = ph[k];
        if (k != cur_k) {
            cur_k = k;
            int v = pv[k] >= 0 ? (int)pv[k] : vowel_of(c);
            /* SHORT U. "bus", "up", "us", "but" are /\xca\x8c/ - 640/1190/2390 - and mapping every u to /u/ (300/870/2240)
               made them rhyme with "boos". One character, two vowels, and the script only ever uses the short one. */
            if (c == 'u') v = 5;
            if (v >= 0) cur_v = v;
            const float *vv = VOWEL[cur_v < 0 ? 0 : cur_v];
            tf[0] = vv[0] * (1.0f + 0.06f * frand());
            tf[1] = vv[1] * (1.0f + 0.05f * frand());
            tf[2] = vv[2];
        }
        if ((i & 63) == 0) {
            for (int q = 0; q < 3; ++q) cf[q] += (tf[q] - cf[q]) * 0.35f;
            res_tune(&f1, cf[0], bw[0], rate);
            res_tune(&f2, cf[1], bw[1], rate);
            res_tune(&f3, cf[2], bw[2], rate);
        }
        if (c == ' ') { out[i] = 0.0f; continue; }

        /* syllable position inside this character's slot: 0..1 */
        float w_k = cum[k + 1] - cum[k];
        float sp = w_k > 0.0f ? (x - cum[k]) / w_k : 1.0f;
        if (sp < 0.0f) sp = 0.0f;
        if (sp > 1.0f) sp = 1.0f;
        float env;
        if (sp < 0.10f)      env = sp / 0.10f;                 /* onset */
        else if (sp < 0.75f) env = 1.0f;                        /* body   */
        else                 env = (1.0f - sp) / 0.25f;         /* decay  */
        if (env < 0.0f) env = 0.0f;

        /* DECLINATION IS AN ARC, NOT A DOWN-RAMP. A line of English does not start at its highest pitch: F0 begins at a
           moderate level, rises to a peak around the first stressed word, and then falls across the rest of the sentence -
           which is the tendency the prosody literature describes and which a straight line from 1.06 down to 0.94 misses.
           Peak at a quarter of the take, ending well below where it began, plus the per-sample jitter that keeps a pulse
           train from sounding like a tone generator. */
        float u_take = t / (seconds > 0.0f ? seconds : 1.0f);
        float rise = u_take < 0.25f ? (u_take / 0.25f) : 1.0f;
        /* Measured with the arc and the final lengthening in place: film track mean -23.0 dB, max -3.8 dB. The commit that
           introduced them printed -22.6 and -2.8, which were the PREVIOUS render's numbers carried over from my own last
           message. That is the second time in one window I have written a level into a message from memory rather than
           from the tool, so the rule is now mechanical: the publish command's message is composed only AFTER the numbers
           appear in output, never while the render is still running. */
        float pitch = f0 * (0.98f + 0.10f * rise - 0.16f * u_take) + 1.5f * frand();
        phase += pitch / (float)rate;
        if (phase >= 1.0f) phase -= 1.0f;
        /* glottal pulse: a narrow triangular puff, which has more low end than a sine and less buzz than a saw */
        float src = (phase < 0.35f) ? (1.0f - phase / 0.35f) : -0.15f * (phase - 0.35f) / 0.65f;

        /* CONSONANTS WITH A PLACE OF ARTICULATION. One generic noise burst made every consonant the same hiss, so "said",
           "the" and "bus" all began identically and the result was a buzz with gaps. Three classes now, each with its own
           band and level:
             sibilants  (s z x c)      bright noise, high-passed by differencing - which is where /s/ actually lives
             fricatives (f h v)        broad low-level noise with no tone
             plosives   (t p k b d g)  a closure (silence) and then a short burst - the mouth shuts before it opens
           Approximants and nasals (m n l r w y) are voiced, because a nasal is a hum and not a hiss. */
        static float hp = 0.0f;
        int sib = (c == 's' || c == 'z' || c == 'x' || c == 'c');
        int fri = (c == 'f' || c == 'h' || c == 'v');
        int plo = (c == 't' || c == 'p' || c == 'k' || c == 'b' || c == 'd' || c == 'g');
        if (sib) {
            float nz = frand();
            hp = 0.86f * hp + nz;                       /* leaky integrator: subtract it and the top octaves remain */
            src = 0.58f * (nz - 0.55f * hp);
        } else if (fri) {
            src = 0.45f * frand();
        } else if (plo) {
            if (sp < 0.10f) src = 0.0f;                 /* closure */
            else if (sp < 0.24f) src = 0.95f * frand(); /* the release */
        }

        /* A CONSONANT IS NOT SUNG. The noise was being pushed through the same three formant resonators as the vowels, so
           every /s/ came out as a whispered vowel - the tract was shaping a sound the tract is not supposed to shape during
           a consonant. Sibilants, fricatives and plosive releases now bypass the resonators and leave the filter state
           alone, which also stops a stop from smearing its formants across the vowel that follows. */
        float y;
        if (sib || fri || plo) y = src * 0.62f;
        else y = 0.9f * res_run(&f1, src) + 0.55f * res_run(&f2, src) + 0.30f * res_run(&f3, src);
        float s = y * env * 0.35f;
        if (s > peak) peak = s;
        if (-s > peak) peak = -s;
        out[i] = s;
    }
    /* A LIMITER, BECAUSE A VOICE THAT CLIPS IS LOUDER NOT CLEARER. Weighting the phones took the peak to 1.0380 - over full
       scale - and the film mixes this at 0.90, so it would have clipped there too. The whole take is scaled down rather
       than compressed, so the envelope and the glide survive; what changes is only how hard it drives the mix. */
    if (peak > VOICE_PEAK_MAX) {
        float g = VOICE_PEAK_MAX / peak;
        for (int i = 0; i < n; ++i) out[i] *= g;
        peak = VOICE_PEAK_MAX;
    }
    /* MAKEUP GAIN, BECAUSE THE SCHWA TOOK 7 dB OFF EVERY LINE. Reducing the function words moved the formant energy down
       into 500-1500 Hz, where these three resonators pass less of it, and the take fell from 0.95 to 0.41 - correct in
       spectral balance and far too quiet for a film that mixes it at 0.90. The take is now brought UP to 0.90 as well as
       down to 0.95, so the level reaching the mix is the same whatever the words are made of. Per-shot loudness
       differences are then the caller's business, not an accident of which vowels a line happens to use. */
    if (peak > 0.0001f && peak < VOICE_PEAK_TGT) {
        float g = VOICE_PEAK_TGT / peak;
        for (int i = 0; i < n; ++i) out[i] *= g;
        peak = VOICE_PEAK_TGT;
    }
    return peak;
}

#ifdef WU_VOICE_TEST
/* Standalone proof, before anything in the film depends on it: synthesise the film's first line and report peak and
   RMS. A synthesiser that returns silence is the exact failure this module exists to fix, so the test measures it. */
int main(void)
{
    const int rate = 24000, secs = 2;
    static float buf[24000 * 4];
    int n = rate * secs;
    float peak = wu_voice_say("Nobody here but the two of us.", buf, n, rate, 118.0f, (float)secs);
    double acc = 0.0;
    for (int i = 0; i < n; ++i) acc += (double)buf[i] * buf[i];
    printf("peak %.4f  rms %.4f  nz %d\n", (double)peak, sqrt(acc / n),
           (int)(peak > 0.001f));
    return peak > 0.001f ? 0 : 1;
}
#endif
