# The aim solver framed one actor and called him "the subject"

## The measurement that found it

A two-hander was staged with the document doing everything right:

    mark A (0.00, 2.20)   b {x 1.62, z 2.65, pose 2}
    look   (0.81, 0.98, 2.48)          <- the midpoint of the pair
    emitted row: eye (0.810, 1.570, 11.306) look (0.810, 0.980, 2.480)
    WU_CAMDBG:   camdbg subj(0.00,2.20) hfa 0.314 hfb 0.331 ok_a 1 ok_b 1 cam(0.81,1.57,11.25) look(0.81,0.98,2.42)
    WU_CAMDBG2:  drawn cam(0.81,1.57,11.25) look(0.81,0.98,2.42)

Every number says the lens is on the pair. The frame says otherwise: A at 0.49 of the width, B clipped by the right edge.
The camera is where the row says it is, so the discrepancy is downstream of the camera.

## It is the aim-by-measurement block

`tools/toon.c`, after the camera is built:

    for (int it = 0; it < 6; ++it) {
        V3 sv = cam_view(&c, v3(sh->ax, 1.05f, sh->az));      /* A's mark */
        ... yaw the camera about its eye until xf = px/RW is in [0.45, 0.55] ...
    }

The comment above it is right about why it exists: "the guard only asks whether feet and head are inside the frame, which
a body standing at the right edge with a shoulder outside still passes". So the fix for a subject drifting off-centre was
to yaw the lens until the subject sits in the middle 10% of the frame. The subject is `sh->ax` -- one actor, always.

Which means the block **undoes any framing the document authored**. Aim between two people, and the loop yaws back until
A is dead centre and B is against the edge. Both the authored `look` and the emitted camera row are correct and inert;
the last thing to touch the lens is the one thing that never knew there were two bodies.

## The fix

    const int two = sh->pose_b > 0 && (sh->cx*sh->cx + sh->cz*sh->cz) < 225.0f;
    const float tgx = two ? 0.5f*(sh->ax + sh->cx) : sh->ax;
    const float tgz = two ? 0.5f*(sh->az + sh->cz) : sh->az;
    V3 sv = cam_view(&c, v3(tgx, 1.05f, tgz));

The centre of a two-shot is the midpoint of its two marks. With no second body `two` is 0 and `tg` is A's mark, so every
single-actor shot in every other film takes the identical path -- this cannot move a frame that has one actor in it.

Measured after: A at 0.35 of the width, B at 0.70, both whole, air on both sides.

## The general lesson, which this tree keeps re-learning

A solver that asks "is the subject framed" and a document that says "the subject is a pair" are two different opinions,
and the solver wins because it runs last. Every guard in this engine measures one body: `toon_framing_holds`, the
aim loop, the reframe search, the visibility mask. One body is the default case and it has been the only case.
