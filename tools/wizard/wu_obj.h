/* wu_obj.h -- C11 OBJ ingest for WuBu3D cast/level models. No deps beyond libc/libm.
 * Parses v/vt/vn/f (triangulates fans, negative relative indices ok),
 * MTL diffuse (Kd) + map_Kd texture path per material group.
 * Downloaded models stay local; this loader is the gap-filler, not a distributor. */
#ifndef WU_OBJ_H
#define WU_OBJ_H
#include <stddef.h>
typedef struct { float x,y,z; } WuV3;
typedef struct { int v[3]; float kd[3]; float uv[3][2]; int tex; } WuTri;
/* tex: index into WuObj.texs, or -1 when the material has no map_Kd.
 * uv is (0,0) for corners whose face token carried no vt index. */
typedef struct {
    WuV3 *verts; size_t nverts, capv;
    WuTri *tris; size_t ntris, capt;
    char (*texs)[512]; int ntexs, captex; /* map_Kd paths, resolved vs the OBJ dir */
    float bmin[3], bmax[3]; /* bounds, for ground-align/scale */
} WuObj;
int  wu_obj_load(const char *path, WuObj *out);   /* 0 ok */
void wu_obj_free(WuObj *o);
float wu_obj_height(const WuObj *o);
#endif
