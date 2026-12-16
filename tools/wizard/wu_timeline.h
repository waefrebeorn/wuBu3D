/* wu_timeline.h -- boards/timeline/nodes: shot list with easing, evaluated at t. C11. */
#ifndef WU_TIMELINE_H
#define WU_TIMELINE_H
#include <math.h>
#include <string.h>
typedef enum { WU_EASE_LINEAR, WU_EASE_INOUT, WU_EASE_BOUNCE, WU_EASE_OVERSHOOT } WuEase;
static inline float wu_ease(WuEase e,float t){
 if(t<0)t=0;
 if(t>1)t=1;
 switch(e){
  case WU_EASE_INOUT: return t*t*(3-2*t);
  case WU_EASE_BOUNCE: return 1.0f-fabsf(sinf(t*3.14159265f*2.5f))*(1-t);
  case WU_EASE_OVERSHOOT: {float u=t-1;return 1+u*u*(2.7f*u+1.7f);}
  default: return t;
 }
}
typedef struct { float start,dur; int cast_id; float x0,x1,y0,y1; WuEase ease; char action[24]; } WuCue;
typedef struct { WuCue cues[256]; int n; float total; } WuTimeline;
static inline int wu_timeline_add(WuTimeline*tl,WuCue c){
 if(tl->n>=256)return -1;
 tl->cues[tl->n++]=c;
 if(c.start+c.dur>tl->total)tl->total=c.start+c.dur;
 return 0;
}
/* evaluate cast position at time t; returns 1 if a cue is active */
static inline int wu_timeline_eval(const WuTimeline*tl,int cast_id,float t,float*x,float*y){
 int found=0;
 for(int i=0;i<tl->n;i++){const WuCue*c=&tl->cues[i];
  if(c->cast_id!=cast_id)continue;
  float u=c->dur>0?(t-c->start)/c->dur:1; if(u<0)continue;
  float e=wu_ease(c->ease,u>1?1:u);
  *x=c->x0+(c->x1-c->x0)*e; *y=c->y0+(c->y1-c->y0)*e; found=1;}
 return found;
}
#endif
