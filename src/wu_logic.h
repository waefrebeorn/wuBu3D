/* wu_logic — module of the wu3d engine (ranges [(677, 798)] of the former single TU). */
#ifndef WU_WU_LOGIC_H
#define WU_WU_LOGIC_H

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include "wu_math.h"
#include "wu_scene.h"

struct Engine;

typedef int (*CondFn)(struct Engine *e, void *user);
typedef void (*ActFn)(struct Engine *e, void *user);
typedef struct {
    const char *name;
    CondFn when;
    ActFn then;
    void *user;
    int fire_once;
    int was, fires;
} Rule;
typedef struct {
    float left, period;
    ActFn action;
    void *user;
    int repeat, done;
} Timer;
typedef struct StateMachine StateMachine;
typedef int (*GuardFn)(StateMachine *m, struct Engine *e);
typedef void (*HookFn)(StateMachine *m);
struct StateMachine {
    const char *state;
    int ntrans;
    struct { const char *from, *to; GuardFn guard; } tr[8];
    HookFn enter, exit;
    float t;
    int transitions;
};
typedef struct Engine {
    Scene *scene;
    float dt, t;
    long frames;
    float acc;
    Rule rules[16];
    int nrules;
    Timer timers[16];
    int ntimers;
    StateMachine *sm[4];
    int nsm;
} Engine;

void eng_init(Engine *, Scene *, float);
void eng_rule(Engine *, const char *, CondFn , ActFn , void *, int);
void eng_timer(Engine *, float , ActFn , void *, int);
void eng_machine(Engine *, StateMachine *);
void sm_transition(StateMachine *, Engine *);
void eng_tick(Engine *);
int eng_advance(Engine *, float , int);

#endif /* WU_WU_LOGIC_H */
