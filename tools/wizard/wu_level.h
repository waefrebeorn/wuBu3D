/* wu_level.h -- level loader: OBJ static mesh + AABB collision proxy + spawn markers.
 * Spawn markers: OBJ objects named spawn_* (o spawn_1) give positions. C11, no deps. */
#ifndef WU_LEVEL_H
#define WU_LEVEL_H
#include "wu_obj.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
typedef struct { char name[32]; float pos[3]; float heading; } WuSpawn;
typedef struct { float bmin[3], bmax[3]; } WuColBox;
typedef struct { WuObj mesh; float spawns[64][3]; int nspawns;
                 WuSpawn spawn_table[64];
                 WuColBox col[64]; int ncol; } WuLevel;
static inline int wu_level_load(const char*path,WuLevel*L){
 memset(L,0,sizeof*L);
 if(wu_obj_load(path,&L->mesh))return -1;
 FILE*f=fopen(path,"r"); if(!f)return 0; char line[1024];
 int in_spawn=0, spawn_verts=0, in_col=0;
 while(fgets(line,sizeof line,f)){
  if(line[0]=='o'&&line[1]==' '){
   char name[64]={0}; sscanf(line+2,"%63s",name);
   in_spawn=strstr(name,"spawn")!=NULL; spawn_verts=0;
   size_t nl=strlen(name);
   in_col=(nl>4&&strcmp(name+nl-4,"_COL")==0)||strncmp(name,"col_",4)==0;
   if(in_col&&L->ncol<64){WuColBox*c=&L->col[L->ncol++];
    c->bmin[0]=c->bmin[1]=c->bmin[2]=1e30f;c->bmax[0]=c->bmax[1]=c->bmax[2]=-1e30f;}
   if(in_spawn&&L->nspawns<64){
    WuSpawn*sp=&L->spawn_table[L->nspawns];
    snprintf(sp->name,sizeof sp->name,"%s",name); sp->heading=0;}
   continue;}
  if(line[0]=='v'&&line[1]==' '){
   float x,y,z; if(sscanf(line+2,"%f %f %f",&x,&y,&z)!=3)continue;
   if(in_col&&L->ncol>0){WuColBox*c=&L->col[L->ncol-1]; float v[3]={x,y,z};
    for(int k=0;k<3;k++){if(v[k]<c->bmin[k])c->bmin[k]=v[k];if(v[k]>c->bmax[k])c->bmax[k]=v[k];}}
   if(in_spawn&&L->nspawns<64){
    if(spawn_verts==0){
     L->spawns[L->nspawns][0]=x;L->spawns[L->nspawns][1]=y;L->spawns[L->nspawns][2]=z;
     L->spawn_table[L->nspawns].pos[0]=x;L->spawn_table[L->nspawns].pos[1]=y;
     L->spawn_table[L->nspawns].pos[2]=z; spawn_verts=1;}
    else if(spawn_verts==1){ /* second marker vertex points the heading */
     float dx=x-L->spawns[L->nspawns][0],dz=z-L->spawns[L->nspawns][2];
     if(dx||dz)L->spawn_table[L->nspawns].heading=atan2f(dx,dz);
     L->nspawns++; in_spawn=0; spawn_verts=0;}}
  }
 }
 if(in_spawn&&spawn_verts==1)L->nspawns++; /* single-vertex spawn, heading 0 */
 fclose(f); return 0;
}
/* collision proxy query: sphere vs *_COL/col_* AABBs (render mesh never collides).
   Returns index of first box hit, or -1. No proxy in file -> -1, ground still works. */
static inline int wu_level_collide(const WuLevel*L,float x,float y,float z,float r){
 float p[3]={x,y,z};
 for(int i=0;i<L->ncol;i++){float d2=0;
  for(int k=0;k<3;k++){float d=p[k]<L->col[i].bmin[k]?L->col[i].bmin[k]-p[k]
                             :p[k]>L->col[i].bmax[k]?p[k]-L->col[i].bmax[k]:0; d2+=d*d;}
  if(d2<=r*r)return i;}
 return -1;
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
