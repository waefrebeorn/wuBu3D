#include <stdio.h>
#include "wu_cut.h"
int main(void){
    WuCut *c=cut_new(4);
    cut_add(c,1.0f,2);
    for(int k=0;k<24;k++){
        float t=(float)k/24.0f;
        printf("k=%2d t=%.6f f=%2d chg=%d\n",k,t,cut_frame(c,t,24.0f),cut_changed(c,t,24.0f));
    }
    return 0;
}
