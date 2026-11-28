/* probe_cam.c — step 2 attack: a camera looking straight down has fwd parallel to up, so
   cross(fwd, up) is the zero vector and the basis silently collapses. Print the basis it produces. */
#define WU3D_NO_MAIN
#include "wu_camera.h"

int main(void)
{
    Cam down = cam_make(v3(0, 5, 0), v3(0, 0, 0), 50.0f, 300, 200);
    printf("top-down  fwd(%.3f %.3f %.3f) right(%.3f %.3f %.3f) up(%.3f %.3f %.3f)\n",
           down.fwd.x, down.fwd.y, down.fwd.z, down.right.x, down.right.y, down.right.z,
           down.up.x, down.up.y, down.up.z);
    float sx, sy, z;
    cam_project(&down, cam_view(&down, v3(1, 0, 0)), &sx, &sy, &z);
    printf("  world x=+1 projects to col %.1f row %.1f depth %.3f\n", sx, sy, z);
    cam_project(&down, cam_view(&down, v3(0, 0, 1)), &sx, &sy, &z);
    printf("  world z=+1 projects to col %.1f row %.1f depth %.3f\n", sx, sy, z);

    Cam updown = cam_make(v3(0, -5, 0), v3(0, 0, 0), 50.0f, 300, 200);
    printf("bottom-up fwd(%.3f %.3f %.3f) right(%.3f %.3f %.3f) up(%.3f %.3f %.3f)\n",
           updown.fwd.x, updown.fwd.y, updown.fwd.z, updown.right.x, updown.right.y, updown.right.z,
           updown.up.x, updown.up.y, updown.up.z);
    return 0;
}
