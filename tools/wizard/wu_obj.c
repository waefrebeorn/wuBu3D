#include "wu_obj.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
static int push_v(WuObj*o,WuV3 v){if(o->nverts==o->capv){o->capv=o->capv?o->capv*2:1024;o->verts=realloc(o->verts,o->capv*sizeof* o->verts);if(!o->verts)return -1;}o->verts[o->nverts++]=v;return 0;}
static int push_t(WuObj*o,WuTri t){if(o->ntris==o->capt){o->capt=o->capt?o->capt*2:1024;o->tris=realloc(o->tris,o->capt*sizeof* o->tris);if(!o->tris)return -1;}o->tris[o->ntris++]=t;return 0;}
/* MTL: name -> Kd, tiny table */
typedef struct{char name[64];float kd[3];} Mat;
static Mat mats[256]; static int nmats;
static void load_mtl(const char*objpath,const char*mtl){
 char path[1024]; const char*slash=strrchr(objpath,'/');
 if(slash)snprintf(path,sizeof path,"%.*s/%s",(int)(slash-objpath),objpath,mtl);
 else snprintf(path,sizeof path,"%s",mtl);
 FILE*f=fopen(path,"r"); if(!f)return; char line[512]; Mat*cur=NULL;
 while(fgets(line,sizeof line,f)){
  if(!strncmp(line,"newmtl ",7)&&nmats<256){cur=&mats[nmats++];snprintf(cur->name,64,"%.63s",line+7);cur->name[strcspn(cur->name,"\r\n")]=0;cur->kd[0]=cur->kd[1]=cur->kd[2]=0.8f;}
  else if(cur&&line[0]=='K'&&line[1]=='d')sscanf(line+2,"%f %f %f",&cur->kd[0],&cur->kd[1],&cur->kd[2]);
 } fclose(f);
}
int wu_obj_load(const char*path,WuObj*out){
 memset(out,0,sizeof*out); nmats=0;
 out->bmin[0]=out->bmin[1]=out->bmin[2]=1e30f; out->bmax[0]=out->bmax[1]=out->bmax[2]=-1e30f;
 FILE*f=fopen(path,"r"); if(!f)return -1;
 char line[2048]; float kd[3]={0.8f,0.8f,0.8f};
 while(fgets(line,sizeof line,f)){
  if(line[0]=='v'&&line[1]==' '){WuV3 v;if(sscanf(line+2,"%f %f %f",&v.x,&v.y,&v.z)==3){
    if(push_v(out,v))return -1;
    float c[3]={v.x,v.y,v.z};for(int i=0;i<3;i++){if(c[i]<out->bmin[i])out->bmin[i]=c[i];if(c[i]>out->bmax[i])out->bmax[i]=c[i];}}}
  else if(!strncmp(line,"mtllib ",7)){char m[256];sscanf(line+7,"%255s",m);load_mtl(path,m);}
  else if(!strncmp(line,"usemtl ",7)){char m[64];sscanf(line+7,"%63s",m);
    for(int i=0;i<nmats;i++)if(!strcmp(mats[i].name,m)){memcpy(kd,mats[i].kd,sizeof kd);break;}}
  else if(line[0]=='f'&&line[1]==' '){
    int idx[64],n=0; char*p=line+2;
    while(*p&&n<64){while(*p==' ')p++;if(!*p||*p=='\n')break;idx[n++]=atoi(p)-1;while(*p&&*p!=' ')p++;}
    for(int i=1;i+1<n;i++){WuTri t;t.v[0]=idx[0];t.v[1]=idx[i];t.v[2]=idx[i+1];memcpy(t.kd,kd,sizeof kd);if(push_t(out,t))return -1;}
  }
 }
 fclose(f); return out->nverts&&out->ntris?0:-1;
}
void wu_obj_free(WuObj*o){free(o->verts);free(o->tris);memset(o,0,sizeof *o);}
float wu_obj_height(const WuObj*o){return o->bmax[1]-o->bmin[1];}
