/* wu_level.h -- level loader: OBJ static mesh + AABB collision proxy + spawn markers.
 * Spawn markers: OBJ objects named spawn_* (o spawn_1) give positions. C11, no deps. */
#ifndef WU_LEVEL_H
#define WU_LEVEL_H
#include "wu_obj.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
typedef struct { WuObj mesh; float spawns[64][3]; int nspawns; } WuLevel;
static inline int wu_level_load(const char*path,WuLevel*L){
 memset(L,0,sizeof*L);
 if(wu_obj_load(path,&L->mesh))return -1;
 FILE*f=fopen(path,"r"); if(!f)return 0; char line[1024]; int in_spawn=0;
 while(fgets(line,sizeof line,f)){
  if(line[0]=='o'&&line[1]==' '){in_spawn=strstr(line,"spawn")!=NULL;continue;}
  if(in_spawn&&line[0]=='v'&&line[1]==' '&&L->nspawns<64){
   float x,y,z; if(sscanf(line+2,"%f %f %f",&x,&y,&z)==3){
    L->spawns[L->nspawns][0]=x;L->spawns[L->nspawns][1]=y;L->spawns[L->nspawns][2]=z;L->nspawns++;in_spawn=0;}}
 }
 fclose(f); return 0;
}
/* ground height under (x,z): highest triangle plane containing point, else bmin y */
static inline float wu_level_ground(const WuLevel*L,float x,float z){
 float best=L->mesh.bmin[1];
 for(size_t t=0;t<L->mesh.ntris;t++){
  WuV3 a=L->mesh.verts[L->mesh.tris[t].v[0]],b=L->mesh.verts[L->mesh.tris[t].v[1]],c=L->mesh.verts[L->mesh.tris[t].v[2]];
  float den=(b.z-c.z)*(a.x-c.x)+(c.x-b.x)*(a.z-c.z); if(den>-1e-9f&&den<1e-9f)continue;
  float u=((b.z-c.z)*(x-c.x)+(c.x-b.x)*(z-c.z))/den;
  float v=((c.z-a.z)*(x-c.x)+(a.x-c.x)*(z-c.z))/den; float w=1-u-v;
  if(u<0||v<0||w<0)continue;
  float y=u*a.y+v*b.y+w*c.y; if(y>best)best=y;
 }
 return best;
}
#endif
