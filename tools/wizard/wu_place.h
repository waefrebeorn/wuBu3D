/* wu_place.h -- cast placer: ground-align + scale a WuObj to a target height. C11. */
#ifndef WU_PLACE_H
#define WU_PLACE_H
#include "wu_obj.h"
typedef struct { float scale, ox, oy, oz; } WuPlacement;
static inline WuPlacement wu_place_ground(const WuObj*o,float target_h,float gx,float gz){
 WuPlacement p; float h=wu_obj_height(o); p.scale=h>0?target_h/h:1;
 p.ox=gx-(o->bmin[0]+o->bmax[0])*0.5f*p.scale;
 p.oy=-o->bmin[1]*p.scale;
 p.oz=gz-(o->bmin[2]+o->bmax[2])*0.5f*p.scale;
 return p;
}
static inline WuV3 wu_place_apply(WuPlacement p,WuV3 v){
 WuV3 r={v.x*p.scale+p.ox, v.y*p.scale+p.oy, v.z*p.scale+p.oz}; return r;
}
#endif
