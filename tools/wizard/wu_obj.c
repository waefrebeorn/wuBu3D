#include "wu_obj.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
static int push_v(WuObj*o,WuV3 v){if(o->nverts==o->capv){o->capv=o->capv?o->capv*2:1024;o->verts=realloc(o->verts,o->capv*sizeof* o->verts);if(!o->verts)return -1;}o->verts[o->nverts++]=v;return 0;}
static int push_t(WuObj*o,WuTri t){if(o->ntris==o->capt){o->capt=o->capt?o->capt*2:1024;o->tris=realloc(o->tris,o->capt*sizeof* o->tris);if(!o->tris)return -1;}o->tris[o->ntris++]=t;return 0;}
/* map_Kd path -> texs index, deduped. Resolved against the OBJ dir so the
 * caller can hand it straight to wu_png_load from any cwd. Backslashes in
 * downloaded MTLs become slashes. */
static int tex_index(WuObj*o,const char*objpath,const char*map){
 char full[512]; const char*slash=strrchr(objpath,'/');
 size_t dn=(map[0]=='/'||!slash)?0:(size_t)(slash-objpath)+1, mn=strlen(map);
 if(dn>400)dn=400; if(mn>511-dn)mn=511-dn;
 if(dn){memcpy(full,objpath,dn-1);full[dn-1]='/';}
 memcpy(full+dn,map,mn); full[dn+mn]=0;
 for(char*p=full;*p;p++)if(*p=='\\')*p='/';
 for(int i=0;i<o->ntexs;i++)if(!strcmp(o->texs[i],full))return i;
 if(o->ntexs==o->captex){o->captex=o->captex?o->captex*2:16;
  o->texs=realloc(o->texs,(size_t)o->captex*sizeof* o->texs);if(!o->texs)return -1;}
 snprintf(o->texs[o->ntexs],512,"%s",full);
 return o->ntexs++;
}
/* MTL: name -> Kd + map_Kd tex index, tiny table */
typedef struct{char name[64];float kd[3];int tex;} Mat;
static Mat mats[256]; static int nmats;
static void load_mtl(WuObj*o,const char*objpath,const char*mtl){
 char path[1024]; const char*slash=strrchr(objpath,'/');
 if(slash)snprintf(path,sizeof path,"%.*s/%s",(int)(slash-objpath),objpath,mtl);
 else snprintf(path,sizeof path,"%s",mtl);
 FILE*f=fopen(path,"r"); if(!f)return; char line[1024]; Mat*cur=NULL;
 while(fgets(line,sizeof line,f)){
  if(!strncmp(line,"newmtl ",7)&&nmats<256){cur=&mats[nmats++];snprintf(cur->name,64,"%.63s",line+7);cur->name[strcspn(cur->name,"\r\n")]=0;cur->kd[0]=cur->kd[1]=cur->kd[2]=0.8f;cur->tex=-1;}
  else if(cur&&line[0]=='K'&&line[1]=='d')sscanf(line+2,"%f %f %f",&cur->kd[0],&cur->kd[1],&cur->kd[2]);
  else if(cur&&!strncmp(line,"map_Kd",6)){
   /* options may precede the file (map_Kd -s 1 1 1 tex.png): file is last token */
   char*p=line+6,*last=NULL;
   while(*p){while(*p==' '||*p=='\t')p++;if(!*p||*p=='\r'||*p=='\n')break;
    last=p;while(*p&&*p!=' '&&*p!='\t'&&*p!='\r'&&*p!='\n')p++;}
   if(last){char map[512];size_t n=strcspn(last," \t\r\n");if(n>=sizeof map)n=sizeof map-1;
    memcpy(map,last,n);map[n]=0;cur->tex=tex_index(o,objpath,map);}}
 } fclose(f);
}
int wu_obj_load(const char*path,WuObj*out){
 memset(out,0,sizeof*out); nmats=0;
 out->bmin[0]=out->bmin[1]=out->bmin[2]=1e30f; out->bmax[0]=out->bmax[1]=out->bmax[2]=-1e30f;
 FILE*f=fopen(path,"r"); if(!f)return -1;
 char line[2048]; float kd[3]={0.8f,0.8f,0.8f}; int tex=-1;
 float (*uvs)[2]=NULL; size_t nuv=0,capuv=0;
 while(fgets(line,sizeof line,f)){
  if(line[0]=='v'&&line[1]==' '){WuV3 v;if(sscanf(line+2,"%f %f %f",&v.x,&v.y,&v.z)==3){
    if(push_v(out,v)){free(uvs);fclose(f);return -1;}
    float c[3]={v.x,v.y,v.z};for(int i=0;i<3;i++){if(c[i]<out->bmin[i])out->bmin[i]=c[i];if(c[i]>out->bmax[i])out->bmax[i]=c[i];}}}
  else if(line[0]=='v'&&line[1]=='t'&&line[2]==' '){float u,v;
   if(sscanf(line+3,"%f %f",&u,&v)==2){
    if(nuv==capuv){capuv=capuv?capuv*2:1024;uvs=realloc(uvs,capuv*sizeof*uvs);if(!uvs){fclose(f);return -1;}}
    uvs[nuv][0]=u;uvs[nuv][1]=v;nuv++;}}
  else if(!strncmp(line,"mtllib ",7)){char m[256];sscanf(line+7,"%255s",m);load_mtl(out,path,m);}
  else if(!strncmp(line,"usemtl ",7)){char m[64];sscanf(line+7,"%63s",m);
    for(int i=0;i<nmats;i++)if(!strcmp(mats[i].name,m)){memcpy(kd,mats[i].kd,sizeof kd);tex=mats[i].tex;break;}}
  else if(line[0]=='f'&&line[1]==' '){
    int idx[64],tidx[64],n=0; char*p=line+2;
    while(*p&&n<64){while(*p==' '||*p=='\t')p++;if(!*p||*p=='\n'||*p=='\r')break;
     int vi=atoi(p); idx[n]=vi<0?(int)out->nverts+vi:vi-1; tidx[n]=-1;
     char*sl=strchr(p,'/');
     if(sl&&sl[1]&&sl[1]!='/'&&sl[1]!=' '){int ti=atoi(sl+1);
      tidx[n]=ti<0?(int)nuv+ti:ti-1;}
     n++;while(*p&&*p!=' '&&*p!='\t')p++;}
    for(int i=1;i+1<n;i++){WuTri t;int c[3]={0,i,i+1};
     for(int k=0;k<3;k++){t.v[k]=idx[c[k]];
      if(tidx[c[k]]>=0&&(size_t)tidx[c[k]]<nuv){t.uv[k][0]=uvs[tidx[c[k]]][0];t.uv[k][1]=uvs[tidx[c[k]]][1];}
      else t.uv[k][0]=t.uv[k][1]=0;}
     memcpy(t.kd,kd,sizeof kd);t.tex=tex;
     if(push_t(out,t)){free(uvs);fclose(f);return -1;}}
  }
 }
 free(uvs); fclose(f); return out->nverts&&out->ntris?0:-1;
}
void wu_obj_free(WuObj*o){free(o->verts);free(o->tris);free(o->texs);memset(o,0,sizeof *o);}
float wu_obj_height(const WuObj*o){return o->bmax[1]-o->bmin[1];}
