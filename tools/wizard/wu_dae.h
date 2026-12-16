/* wu_dae.h -- DAE (Collada) joint/weight scan: names + counts, bridge to wu_skin.
 * Full geometry stays with engine importer; this audits rigs before repair. C11. */
#ifndef WU_DAE_H
#define WU_DAE_H
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
typedef struct { char joints[128][64]; int njoints; long vcount_count; int has_skin; } WuDaeInfo;
static inline int wu_dae_scan(const char*path,WuDaeInfo*out){
 memset(out,0,sizeof*out);
 FILE*f=fopen(path,"rb"); if(!f)return -1;
 fseek(f,0,SEEK_END); long sz=ftell(f); fseek(f,0,SEEK_SET);
 char*d=malloc(sz+1); if(fread(d,1,sz,f)!=(size_t)sz){fclose(f);free(d);return -1;}
 fclose(f); d[sz]=0;
 out->has_skin=strstr(d,"<skin")!=NULL;
 const char*p=d;
 while((p=strstr(p,"<node"))&&out->njoints<128){
  const char*id=strstr(p,"id=\""); const char*end=strchr(p,'>');
  if(id&&end&&id<end){id+=4; const char*q=strchr(id,'"');
   if(q&&(size_t)(q-id)<64){memcpy(out->joints[out->njoints],id,q-id);out->joints[out->njoints][q-id]=0;out->njoints++;}}
  p=end?end+1:p+5;}
 const char*vc=strstr(d,"<vcount>");
 if(vc){vc+=8; while(*vc&&*vc!='<'){char*e; long v=strtol(vc,&e,10); if(e==vc)break; out->vcount_count++; (void)v; vc=e;}}
 free(d); return 0;
}
#endif
