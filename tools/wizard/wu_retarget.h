/* wu_retarget.h -- joint-name retarget map + procedural walk/idle joint angles.
 * Maps source rig joint names to canonical 15-joint layout by name matching. C11. */
#ifndef WU_RETARGET_H
#define WU_RETARGET_H
#include <string.h>
#include <ctype.h>
#include <math.h>
static const char *WU_CANON_JOINTS[15] = {
 "root","spine","chest","neck","head",
 "shoulder_l","elbow_l","wrist_l","shoulder_r","elbow_r","wrist_r",
 "hip_l","knee_l","hip_r","knee_r"};
static inline int wu_retarget_match(const char*src){
 char low[64]; size_t n=strlen(src); if(n>63)n=63;
 for(size_t i=0;i<n;i++)low[i]=tolower((unsigned char)src[i]);
 low[n]=0;
 for(int i=0;i<15;i++)if(strstr(low,WU_CANON_JOINTS[i]))return i;
 if(strstr(low,"pelvis")||strstr(low,"hips"))return 0;
 if(strstr(low,"torso"))return 1;
 if(strstr(low,"skull"))return 4;
 return -1;
}
/* walk cycle joint swing angles (radians) at phase t seconds, speed m/s */
static inline void wu_walk_angles(float t,float speed,float angles[15]){
 float ph=t*speed*3.14159265f;
 for(int i=0;i<15;i++)angles[i]=0;
 angles[11]=sinf(ph)*0.55f;  angles[13]=sinf(ph+3.14159265f)*0.55f;
 angles[12]=fmaxf(0,-sinf(ph))*0.7f; angles[14]=fmaxf(0,sinf(ph))*0.7f;
 angles[5]=sinf(ph+3.14159265f)*0.4f; angles[8]=sinf(ph)*0.4f;
 angles[6]=-0.3f-fmaxf(0,sinf(ph))*0.3f; angles[9]=-0.3f-fmaxf(0,-sinf(ph))*0.3f;
 angles[1]=sinf(ph*2)*0.05f;
}
static inline void wu_idle_angles(float t,float angles[15]){
 for(int i=0;i<15;i++)angles[i]=0;
 angles[1]=sinf(t*1.4f)*0.02f; angles[5]=0.08f+sinf(t*1.4f)*0.02f;
 angles[8]=0.08f+sinf(t*1.4f)*0.02f; angles[6]=-0.15f; angles[9]=-0.15f;
}
#endif
