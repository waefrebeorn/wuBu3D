/* wu_weights.h -- skin weight repair: sanitize, prune, renormalize, rigidize. C11. */
#ifndef WU_WEIGHTS_H
#define WU_WEIGHTS_H
#include <math.h>
#include <string.h>
#define WU_MAX_INF 4
typedef struct { int bone[WU_MAX_INF]; float w[WU_MAX_INF]; } WuWeights;
static inline int wu_weights_repair(WuWeights*v,int nbones){
 int fixed=0; float sum=0;
 for(int i=0;i<WU_MAX_INF;i++){
  if(v->bone[i]<0||v->bone[i]>=nbones||!(v->w[i]>0)||v->w[i]!=v->w[i]){if(v->w[i]!=0)fixed++;v->bone[i]=0;v->w[i]=0;}
  if(v->w[i]<0.01f&&v->w[i]>0){v->w[i]=0;fixed++;}
  sum+=v->w[i];}
 if(sum<=0){v->bone[0]=0;v->w[0]=1;return fixed+1;}
 for(int i=0;i<WU_MAX_INF;i++)v->w[i]/=sum;
 return fixed;
}
static inline void wu_weights_rigidize(WuWeights*v){
 int best=0;for(int i=1;i<WU_MAX_INF;i++)if(v->w[i]>v->w[best])best=i;
 for(int i=0;i<WU_MAX_INF;i++)v->w[i]=(i==best)?1.0f:0.0f;
}
#endif
