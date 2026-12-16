/* wu_texsample.h -- texture sampling: nearest/bilinear, wrap/clamp. C11. */
#ifndef WU_TEXSAMPLE_H
#define WU_TEXSAMPLE_H
#include "wu_png.h"
#include <math.h>
static inline void wu_tex_nearest(const WuPng*t,float u,float v,float rgb[3]){
 u=u-floorf(u); v=v-floorf(v);
 int x=(int)(u*t->w)%t->w, y=(int)((1-v)*t->h)%t->h;
 const unsigned char*p=t->px+(y*t->w+x)*t->channels;
 rgb[0]=p[0]/255.0f; rgb[1]=t->channels>1?p[1]/255.0f:rgb[0]; rgb[2]=t->channels>2?p[2]/255.0f:rgb[0];
}
static inline void wu_tex_bilinear(const WuPng*t,float u,float v,float rgb[3]){
 float fx=(u-floorf(u))*t->w-0.5f, fy=(1-(v-floorf(v)))*t->h-0.5f;
 int x0=(int)floorf(fx), y0=(int)floorf(fy);
 float ax=fx-x0, ay=fy-y0; rgb[0]=rgb[1]=rgb[2]=0;
 for(int j=0;j<2;j++)for(int i=0;i<2;i++){
  int x=((x0+i)%t->w+t->w)%t->w, y=((y0+j)%t->h+t->h)%t->h;
  float w=(i?ax:1-ax)*(j?ay:1-ay);
  const unsigned char*p=t->px+(y*t->w+x)*t->channels;
  rgb[0]+=w*p[0]/255.0f;
  rgb[1]+=w*(t->channels>1?p[1]:p[0])/255.0f;
  rgb[2]+=w*(t->channels>2?p[2]:p[0])/255.0f;}
}
#endif
