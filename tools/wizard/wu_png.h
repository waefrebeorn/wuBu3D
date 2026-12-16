/* wu_png.h -- C11 PNG decode (8-bit RGB/RGBA/grey), own inflate, no deps.
 * For MTL map_Kd textures from downloaded models (local use only). */
#ifndef WU_PNG_H
#define WU_PNG_H
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdio.h>
typedef struct { int w,h,channels; unsigned char *px; } WuPng;
typedef struct { const unsigned char *d; size_t len,pos; uint32_t bitbuf; int bitcnt; } Infl;
static int infl_bits(Infl*s,int n){while(s->bitcnt<n){if(s->pos>=s->len)return -1;s->bitbuf|=((uint32_t)s->d[s->pos++])<<s->bitcnt;s->bitcnt+=8;}int v=s->bitbuf&((1u<<n)-1);s->bitbuf>>=n;s->bitcnt-=n;return v;}
typedef struct { uint16_t counts[16]; uint16_t symbols[288]; } Huff;
static int huff_build(Huff*h,const unsigned char*lengths,int n){
 memset(h->counts,0,sizeof h->counts);
 for(int i=0;i<n;i++)h->counts[lengths[i]]++;
 if(h->counts[0]==n)return -1;
 int offs[16]={0};
 for(int i=1;i<15;i++)offs[i+1]=offs[i]+h->counts[i];
 for(int i=0;i<n;i++)if(lengths[i])h->symbols[offs[lengths[i]]++]=i;
 return 0;
}
static int huff_decode(Infl*s,const Huff*h){
 int code=0,first=0,index=0;
 for(int len=1;len<16;len++){int b=infl_bits(s,1);if(b<0)return -1;code|=b;
  int count=h->counts[len];
  if(code-first<count)return h->symbols[index+(code-first)];
  index+=count;first=(first+count)<<1;code<<=1;}
 return -1;
}
static const int LEN_BASE[]={3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
static const int LEN_EXT[]={0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
static const int DIST_BASE[]={1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
static const int DIST_EXT[]={0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};
static int inflate_data(const unsigned char*in,size_t inlen,unsigned char**out,size_t*outlen){
 Infl s={in,inlen,0,0,0}; size_t cap=1<<16,n=0; unsigned char*buf=malloc(cap); if(!buf)return -1;
 for(;;){int final=infl_bits(&s,1),type=infl_bits(&s,2); if(final<0||type<0)goto fail;
  if(type==0){s.bitcnt=0;s.bitbuf=0;if(s.pos+4>s.len)goto fail;
   int len=s.d[s.pos]|(s.d[s.pos+1]<<8);s.pos+=4;
   if(s.pos+len>s.len)goto fail;
   while(n+len>cap){cap*=2;buf=realloc(buf,cap);}
   memcpy(buf+n,s.d+s.pos,len);n+=len;s.pos+=len;}
  else{Huff lh,dh; unsigned char lengths[320];
   if(type==1){for(int i=0;i<144;i++)lengths[i]=8;for(int i=144;i<256;i++)lengths[i]=9;
    for(int i=256;i<280;i++)lengths[i]=7;
    for(int i=280;i<288;i++)lengths[i]=8;
    if(huff_build(&lh,lengths,288))goto fail;
    for(int i=0;i<32;i++)lengths[i]=5;
    if(huff_build(&dh,lengths,32))goto fail;}
   else if(type==2){int hlit=infl_bits(&s,5)+257,hdist=infl_bits(&s,5)+1,hclen=infl_bits(&s,4)+4;
    static const int order[]={16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
    unsigned char cl[19]={0};
    for(int i=0;i<hclen;i++)cl[order[i]]=infl_bits(&s,3);
    Huff ch; if(huff_build(&ch,cl,19))goto fail;
    int total=hlit+hdist,i=0;
    while(i<total){int sym=huff_decode(&s,&ch);if(sym<0)goto fail;
     if(sym<16)lengths[i++]=sym;
     else if(sym==16){int rep=3+infl_bits(&s,2);unsigned char prev=lengths[i-1];while(rep--)lengths[i++]=prev;}
     else if(sym==17){int rep=3+infl_bits(&s,3);while(rep--)lengths[i++]=0;}
     else{int rep=11+infl_bits(&s,7);while(rep--)lengths[i++]=0;}}
    if(huff_build(&lh,lengths,hlit)||huff_build(&dh,lengths+hlit,hdist))goto fail;}
   else goto fail;
   for(;;){int sym=huff_decode(&s,&lh);if(sym<0)goto fail;
    if(sym==256)break;
    if(sym<256){if(n+1>cap){cap*=2;buf=realloc(buf,cap);}buf[n++]=sym;}
    else{sym-=257;if(sym>=29)goto fail;
     int len=LEN_BASE[sym]+infl_bits(&s,LEN_EXT[sym]);
     int dsym=huff_decode(&s,&dh);if(dsym<0||dsym>=30)goto fail;
     int dist=DIST_BASE[dsym]+infl_bits(&s,DIST_EXT[dsym]);
     if((size_t)dist>n)goto fail;
     while(n+len>cap){cap*=2;buf=realloc(buf,cap);}
     for(int i=0;i<len;i++){buf[n]=buf[n-dist];n++;}}}}
  if(final)break;}
 *out=buf;*outlen=n;return 0;
fail:free(buf);return -1;
}
static int __attribute__((unused)) wu_png_load(const char*path,WuPng*out){
 memset(out,0,sizeof*out);
 FILE*f=fopen(path,"rb");if(!f)return -1;
 fseek(f,0,SEEK_END);long sz=ftell(f);fseek(f,0,SEEK_SET);
 unsigned char*d=malloc(sz);if(fread(d,1,sz,f)!=(size_t)sz){fclose(f);free(d);return -1;}fclose(f);
 static const unsigned char sig[8]={137,80,78,71,13,10,26,10};
 if(sz<8||memcmp(d,sig,8)){free(d);return -1;}
 int w=0,h=0,depth=0,ctype=0; unsigned char*idat=NULL;size_t idatlen=0,idatcap=0;
 size_t pos=8;
 while(pos+8<=(size_t)sz){uint32_t len=(d[pos]<<24)|(d[pos+1]<<16)|(d[pos+2]<<8)|d[pos+3];
  const unsigned char*type=d+pos+4;const unsigned char*data=d+pos+8;
  if(pos+12+len>(size_t)sz)break;
  if(!memcmp(type,"IHDR",4)){w=(data[0]<<24)|(data[1]<<16)|(data[2]<<8)|data[3];
   h=(data[4]<<24)|(data[5]<<16)|(data[6]<<8)|data[7];depth=data[8];ctype=data[9];}
  else if(!memcmp(type,"IDAT",4)){if(idatlen+len>idatcap){idatcap=(idatlen+len)*2;idat=realloc(idat,idatcap);}
   memcpy(idat+idatlen,data,len);idatlen+=len;}
  else if(!memcmp(type,"IEND",4))break;
  pos+=12+len;}
 free(d);
 if(!w||depth!=8||(ctype!=2&&ctype!=6&&ctype!=0)){free(idat);return -1;}
 int ch=ctype==6?4:ctype==2?3:1;
 unsigned char*raw=NULL;size_t rawlen=0;
 /* zlib stream: skip 2-byte header */
 if(inflate_data(idat+2,idatlen-2,&raw,&rawlen)){free(idat);return -1;}
 free(idat);
 size_t stride=(size_t)w*ch;
 if(rawlen<(stride+1)*(size_t)h){free(raw);return -1;}
 unsigned char*px=malloc(stride*h);
 for(int y=0;y<h;y++){int filter=raw[y*(stride+1)];
  unsigned char*row=px+y*stride;const unsigned char*src=raw+y*(stride+1)+1;
  const unsigned char*prev=y?px+(y-1)*stride:NULL;
  for(size_t x=0;x<stride;x++){int a=x>=(size_t)ch?row[x-ch]:0,b=prev?prev[x]:0,c=(prev&&x>=(size_t)ch)?prev[x-ch]:0,v=src[x];
   switch(filter){case 0:break;case 1:v+=a;break;case 2:v+=b;break;case 3:v+=(a+b)/2;break;
    case 4:{int p=a+b-c,pa=abs(p-a),pb=abs(p-b),pc=abs(p-c);v+=(pa<=pb&&pa<=pc)?a:(pb<=pc?b:c);break;}
    default:free(raw);free(px);return -1;}
   row[x]=v;}}
 free(raw);
 out->w=w;out->h=h;out->channels=ch;out->px=px;return 0;
}
#endif
