/* ctl_nudge.h -- the control for cut_grammar: the same three shots twice, once as a nudge and once as a cut. Not
 * compiled into any film; run with `./cut_grammar tools/ctl_nudge.h` and it must FAIL one nudge. */
static const ToonShot TOON_SHOT[3] = {
    { 5, 1.000f, {0.000f,1.280f,6.000f}, {0.000f,1.260f,0.000f}, 40.0f, 0.0f, 0.0f, 0, 0.340f },
    { 5, 1.000f, {0.500f,1.280f,6.000f}, {0.000f,1.260f,0.000f}, 40.0f, 0.0f, 0.0f, 0, 0.340f },
    { 5, 1.000f, {0.000f,1.280f,3.500f}, {0.000f,1.260f,0.000f}, 40.0f, 0.0f, 0.0f, 0, 0.620f },
};
