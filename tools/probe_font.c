#include <stdio.h>
#include <stdlib.h>
#include "wu_font_anton.h"
int main(void){
    size_t total=(size_t)WU_ANTON_W*WU_ANTON_H;
    unsigned char *buf=calloc(total,1);
    size_t o=0,i=0;
    while(i+1<(size_t)WU_ANTON_RLE && o<total){
        unsigned char c=wu_anton_rle[i++];
        if(c&0x80){int n=c&0x7f;unsigned char v=wu_anton_rle[i++];while(n-->0&&o<total)buf[o++]=v;}
        else{int n=c;while(n-->0&&i<(size_t)WU_ANTON_RLE&&o<total)buf[o++]=wu_anton_rle[i++];}
    }
    size_t nz=0;for(size_t k=0;k<total;k++)if(buf[k])nz++;
    printf("decoded %zu/%zu, nonzero %zu\n",o,total,nz);
    printf("stream head: %d %d %d %d\n",wu_anton_rle[0],wu_anton_rle[1],wu_anton_rle[2],wu_anton_rle[3]);
    for(int g=0;g<4;g++)printf("g%d adv %d at (%d,%d) %dx%d\n",g,wu_anton_adv[g],wu_anton_x[g],wu_anton_y[g],wu_anton_w[g],wu_anton_h[g]);
    int g='k'-WU_ANTON_FIRST,sum=0;
    printf("'k' adv %d at (%d,%d) %dx%d\n",wu_anton_adv[g],wu_anton_x[g],wu_anton_y[g],wu_anton_w[g],wu_anton_h[g]);
    for(int y=0;y<wu_anton_h[g];y++)for(int x=0;x<wu_anton_w[g];x++)sum+=buf[(size_t)(wu_anton_y[g]+y)*WU_ANTON_W+wu_anton_x[g]+x];
    printf("'k' sum %d\n",sum);
    return 0;
}
