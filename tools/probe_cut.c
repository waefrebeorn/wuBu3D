#include <stdio.h>
#include "wu_cut.h"
#define PCUT_FPS 24.0f /* probe frame rate: sweep, times and cut calls must agree */
int main(void){
    WuCut *c=cut_new(4);
    cut_add(c,1.0f,2);
    for(int k=0;k<(int)PCUT_FPS;k++){
        float t=(float)k/PCUT_FPS;
        printf("k=%2d t=%.6f f=%2d chg=%d\n",k,t,cut_frame(c,t,PCUT_FPS),cut_changed(c,t,PCUT_FPS));
    }
    return 0;
}
