/* Scan-v3 rule test: zero-valid binds, invalid repairs by distance, clean untouched. */
#include <stdio.h>
#include <assert.h>
#include <math.h>
#include "../../src/wu_skin.h"
int main(void){
    V3 a[2]={{0,0,0},{10,0,0}}, b[2]={{0,1,0},{10,1,0}};
    float pos[12]={0,0,0, 0,0,0, 9,0,0, 5,0,0};
    float W[8]={0.25f,0.75f, 0,0, NAN,-1.0f, 0.005f,0.005f};
    SkinRepairReport r;
    int fixed=skin_repair_classified(W,4,2,a,b,pos,&r);
    assert(fixed==2 && r.clean==2 && r.bind_fallback==1 && r.by_distance==1);
    assert(W[0]==0.25f && W[1]==0.75f);          /* clean row unchanged */
    assert(W[2]==1.0f && W[3]==0.0f);            /* zero-valid holds bind, not distance */
    assert(W[5]>0.9f && W[4]+W[5]>0.999f);       /* invalid near bone 1 -> bone 1 */
    assert(fabsf(W[6]-0.5f)<1e-6f);              /* tiny valid kept, renormalised */
    float W2[2]={NAN,0};                          /* no geometry: invalid binds */
    assert(skin_repair_classified(W2,1,2,NULL,NULL,NULL,&r)==1 && r.bind_fallback==1 && W2[0]==1.0f);
    assert(skin_repair_classified(NULL,1,2,a,b,pos,&r)==-1);
    printf("repair_classified_test PASS clean=%d bind=%d dist=%d\n",2,1,1);
    return 0;
}
