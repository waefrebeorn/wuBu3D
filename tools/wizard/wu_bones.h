/* wu_bones.h -- bone matrices + linear blend skinning. C11. */
#ifndef WU_BONES_H
#define WU_BONES_H
#include "wu_obj.h"
#include "wu_weights.h"
#include <math.h>
#include <string.h>
typedef struct { float m[16]; } WuMat4; /* row-major */
static inline WuMat4 wu_mat_identity(void){WuMat4 r;memset(r.m,0,sizeof r.m);
 r.m[0]=r.m[5]=r.m[10]=r.m[15]=1;return r;}
static inline WuMat4 wu_mat_mul(const WuMat4*a,const WuMat4*b){
 WuMat4 r;for(int i=0;i<4;i++)for(int j=0;j<4;j++){float s=0;
  for(int k=0;k<4;k++)s+=a->m[i*4+k]*b->m[k*4+j];
  r.m[i*4+j]=s;}return r;}
static inline WuMat4 wu_mat_translate(float x,float y,float z){
 WuMat4 r=wu_mat_identity();r.m[3]=x;r.m[7]=y;r.m[11]=z;return r;}
static inline WuMat4 wu_mat_rotz(float a){
 WuMat4 r=wu_mat_identity();float c=cosf(a),s=sinf(a);
 r.m[0]=c;r.m[1]=-s;r.m[4]=s;r.m[5]=c;return r;}
static inline WuV3 wu_mat_apply(const WuMat4*m,WuV3 v){
 WuV3 r={m->m[0]*v.x+m->m[1]*v.y+m->m[2]*v.z+m->m[3],
         m->m[4]*v.x+m->m[5]*v.y+m->m[6]*v.z+m->m[7],
         m->m[8]*v.x+m->m[9]*v.y+m->m[10]*v.z+m->m[11]};return r;}
static inline WuV3 wu_skin_vertex(WuV3 v,const WuWeights*w,const WuMat4*bones,int nbones){
 WuV3 r={0,0,0};
 for(int i=0;i<WU_MAX_INF;i++){if(w->w[i]<=0)continue;
  int b=w->bone[i]; if(b<0||b>=nbones)b=0;
  WuV3 p=wu_mat_apply(&bones[b],v);
  r.x+=p.x*w->w[i];r.y+=p.y*w->w[i];r.z+=p.z*w->w[i];}
 return r;
}
#endif
