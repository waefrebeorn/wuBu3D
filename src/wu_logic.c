/* wu_logic implementation. */
#define _POSIX_C_SOURCE 200809L
#include "wu_logic.h"
#include <stdio.h>
#include <string.h>


/* ---------------------------------------------------------------- game logic */

struct Engine;                       /* forward: guards and rules take a pointer to it */
















void eng_init(Engine *e, Scene *s, float fps)
{
    memset(e, 0, sizeof(*e));
    e->scene = s;
    e->dt = 1.0f / fps;
}

void eng_rule(Engine *e, const char *name, CondFn when, ActFn then, void *user, int once)
{
    Rule *r = &e->rules[e->nrules++];
    r->name = name; r->when = when; r->then = then; r->user = user; r->fire_once = once;
}

void eng_timer(Engine *e, float secs, ActFn act, void *user, int repeat)
{
    Timer *t = &e->timers[e->ntimers++];
    t->left = t->period = secs; t->action = act; t->user = user; t->repeat = repeat;
}

void eng_machine(Engine *e, StateMachine *m) { e->sm[e->nsm++] = m; }

void sm_transition(StateMachine *m, Engine *e)
{
    for (int i = 0; i < m->ntrans; ++i) {
        if (strcmp(m->tr[i].from, m->state) != 0 && strcmp(m->tr[i].from, "*") != 0) continue;
        if (m->tr[i].guard && m->tr[i].guard(m, e)) {
            if (m->exit) m->exit(m);
            m->state = m->tr[i].to;
            m->t = 0.0f;
            m->transitions++;
            if (m->enter) m->enter(m);
            break;                       /* one transition per tick, always */
        }
    }
    m->t += e->dt;
}

void eng_tick(Engine *e)
{
    for (int i = 0; i < e->nrules; ++i) {
        Rule *r = &e->rules[i];
        int now = r->when ? r->when(e, r->user) : 0;
        if (now && (!r->was || !r->fire_once)) {
            if (r->then) r->then(e, r->user);
            r->fires++;
        }
        r->was = now;
    }
    for (int i = 0; i < e->ntimers; ++i) {
        Timer *t = &e->timers[i];
        if (t->done) continue;
        t->left -= e->dt;
        if (t->left <= 0.0f) {
            if (t->action) t->action(e, t->user);
            if (t->repeat) t->left += t->period; else t->done = 1;
        }
    }
    for (int i = 0; i < e->nsm; ++i) sm_transition(e->sm[i], e);
    scene_update(e->scene);
    e->t += e->dt;
    e->frames++;
}

/* wall time -> whole fixed steps, with a backlog cap so a hitch cannot spiral */
int eng_advance(Engine *e, float wall_dt, int max_steps)
{
    e->acc += wall_dt;
    int n = 0;
    while (e->acc >= e->dt && n < max_steps) { eng_tick(e); e->acc -= e->dt; n++; }
    if (e->acc > e->dt * (float)max_steps) e->acc = 0.0f;
    return n;
}

