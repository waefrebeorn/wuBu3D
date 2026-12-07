/* film_street_local.h -- per-prop dimensions for the platform set in film_street.c (bed, track, signal,
   bench, board, luggage, fence), split out of the .c by the size gate. Every value is the exact literal
   it replaced in the hardcode pass; the same number with a different meaning gets a different name
   (0.14f is a sleeper height, a rail height and a rail width). Internal to the street lane. */
#ifndef FILM_STREET_LOCAL_H
#define FILM_STREET_LOCAL_H

/* Per-prop dimensions for the platform set below (bed, track, signal, bench, board, luggage, fence). Every
   value is the exact literal it replaced; the same number with a different meaning gets a different name
   (0.14f is a sleeper's height, a rail's height and a rail's width here). */
#define FS_BED_Y            0.226f  /* ballast bed height: the walking plane (film_street stand_y), measured */
#define FS_BED_TILE_W       4.0f    /* ballast tile width and x step */
#define FS_BED_TILE_D       2.25f   /* ballast tile depth and z step */
#define FS_BED_X0           -16.0f  /* bed spans x -16..16 */
#define FS_BED_Z0           3.0f    /* bed front edge z */
#define FS_BED_TEX_U        2.2f    /* ballast texture repeat across a tile */
#define FS_BED_TEX_V        1.2f    /* ballast texture repeat along a tile */
#define FS_SLEEPER_N        26      /* sleepers under the rails */
#define CITY_ROOF_R         0.22f   /* shared roof-lid tint (terrace + end blocks) */
#define CITY_ROOF_G         0.24f
#define CITY_ROOF_B         0.28f
#define FS_SLEEPER_X0       -9.0f   /* first sleeper centre x */
#define FS_SLEEPER_STEP     0.72f   /* sleeper spacing */
#define FS_SLEEPER_Y        0.07f   /* sleeper centre height */
#define FS_SLEEPER_Z        -0.30f  /* sleeper row centre z */
#define FS_SLEEPER_W        0.20f
#define FS_SLEEPER_H        0.14f
#define FS_SLEEPER_D        2.10f
#define FS_RAIL_Y           0.21f   /* rail centre height */
#define FS_RAIL_Z           0.72f   /* rail centre offset from track centre (half gauge) */
#define FS_RAIL_LEN         20.0f
#define FS_RAIL_H           0.14f
#define FS_RAIL_W           0.14f
#define FS_SIG_X            3.40f   /* signal mast/head/lamp column x */
#define FS_SIG_MAST_Y       1.55f
#define FS_SIG_MAST_Z       -1.85f
#define FS_SIG_MAST_W       0.13f
#define FS_SIG_MAST_H       3.10f
#define FS_SIG_MAST_D       0.13f
#define FS_SIG_HEAD_Y       2.75f   /* head centre height; also the middle lamp */
#define FS_SIG_HEAD_Z       -1.80f
#define FS_SIG_HEAD_W       0.62f
#define FS_SIG_HEAD_H       1.45f
#define FS_SIG_HEAD_D       0.24f
#define FS_SIG_FACE_X0      3.14f   /* face plate corners */
#define FS_SIG_FACE_X1      3.66f
#define FS_SIG_FACE_Y0      2.09f
#define FS_SIG_FACE_Y1      3.41f
#define FS_SIG_FACE_Z       -1.672f /* 2 cm proud of the head front */
#define FS_SIG_RIM_X0       3.12f   /* rim strip above the plate */
#define FS_SIG_RIM_X1       3.68f
#define FS_SIG_RIM_Y0       3.43f
#define FS_SIG_RIM_Y1       3.47f
#define FS_SIG_RIM_Z        -1.660f
#define FS_SIG_LENS_Z       -1.66f  /* lens plane */
#define FS_SIG_LAMP_TOP_Y   3.22f
#define FS_SIG_LAMP_BOT_Y   2.28f
#define FS_SIG_DARK   (const float[3]){ 0.09f, 0.09f, 0.10f }   /* unlit lens glass */
#define FS_SIG_RED    (const float[3]){ 1.00f, 0.16f, 0.12f }
#define FS_SIG_AMBER  (const float[3]){ 1.00f, 0.72f, 0.14f }
#define FS_SIG_GRN    (const float[3]){ 0.22f, 1.00f, 0.34f }
#define FS_SIG_WHITE  (const float[3]){ 1.00f, 0.98f, 0.92f }
#define FS_BENCH_Z          1.92f   /* bench row: legs, seat and arms share the z */
#define FS_BENCH_LEG_X0     -4.10f
#define FS_BENCH_LEG_X1     -1.86f
#define FS_BENCH_LEG_Y      0.22f
#define FS_BENCH_LEG_W      0.07f
#define FS_BENCH_LEG_H      0.44f
#define FS_BENCH_DEPTH      0.30f   /* leg and arm depth */
#define FS_BENCH_SEAT_X     -3.60f
#define FS_BENCH_SEAT_Y     0.45f
#define FS_BENCH_SEAT_W     1.10f
#define FS_BENCH_SEAT_H     0.06f
#define FS_BENCH_SEAT_D     0.34f
#define FS_BENCH_SLAT_Y0    0.62f   /* first back slat centre height */
#define FS_BENCH_SLAT_STEP  0.17f
#define FS_BENCH_SLAT_Z     1.75f
#define FS_BENCH_SLAT_H     0.11f
#define FS_BENCH_SLAT_D     0.05f
#define FS_BENCH_ARM_X1     -3.10f
#define FS_BENCH_ARM_Y      0.74f
#define FS_BENCH_ARM_W      0.05f
#define FS_BOARD_X          1.05f   /* timetable board centre */
#define FS_BOARD_Y          1.02f
#define FS_BOARD_Z          1.86f   /* board and its posts share the z */
#define FS_BOARD_W          1.30f
#define FS_BOARD_H          0.86f
#define FS_BOARD_D          0.06f
#define FS_BOARD_POST_X0    0.50f
#define FS_BOARD_POST_X1    1.60f
#define FS_BOARD_POST_Y     0.55f
#define FS_BOARD_POST_W     0.06f
#define FS_BOARD_POST_H     1.10f
#define FS_PAPER_X0         0.62f   /* paper timetable corners */
#define FS_PAPER_X1         1.48f
#define FS_PAPER_Y0         1.20f
#define FS_PAPER_Y1         1.62f
#define FS_PAPER_Z          1.815f
#define FS_RULE_N           5       /* printed rules on the timetable */
#define FS_RULE_X0          0.70f
#define FS_RULE_X1          1.40f
#define FS_RULE_Y0          1.28f   /* first rule centre height */
#define FS_RULE_STEP        0.062f
#define FS_RULE_H           0.016f
#define FS_RULE_Z           1.812f
#define FS_CASE1_TINT (const float[3]){ 0.34f, 0.26f, 0.20f }   /* luggage, left case */
#define FS_CASE2_TINT (const float[3]){ 0.40f, 0.31f, 0.22f }   /* luggage, case on top */
#define FS_BAG_TINT   (const float[3]){ 0.22f, 0.26f, 0.34f }   /* luggage, bag */
#define FS_FENCE_N        9         /* fence posts */
#define FS_FENCE_X0       -6.40f    /* first post x */
#define FS_FENCE_STEP     1.02f     /* post spacing */
#define FS_FENCE_POST_Y   0.48f
#define FS_FENCE_Z        1.85f     /* fence row z (behind the waiting marks, see the fence note below) */
#define FS_FENCE_POST_W   0.08f
#define FS_FENCE_POST_H   0.96f
#define FS_FENCE_POST_D   0.08f
#define FS_FENCE_RAIL_X   -2.30f    /* rail centre x (the rails span the posts) */
#define FS_FENCE_RAIL_TOP_Y 0.92f
#define FS_FENCE_RAIL_BOT_Y 0.52f
#define FS_FENCE_RAIL_LEN 8.30f
#define FS_FENCE_RAIL_W   0.05f
#define FS_FENCE_RAIL_H   0.05f

/* The lane car's paint/glass/lamp colours and wheel geometry (film_street.c car block).
   Named once here instead of repeated as bare literals at every panel; values unchanged. */
#define CAR_RED_R       168
#define CAR_RED_G       40
#define CAR_RED_B       36
#define CAR_GLASS_R     38
#define CAR_GLASS_G     44
#define CAR_GLASS_B     56
#define CAR_BUMPER_R    44
#define CAR_BUMPER_G    46
#define CAR_BUMPER_B    52
#define CAR_HEADLAMP_R  250
#define CAR_HEADLAMP_G  236
#define CAR_HEADLAMP_B  190
#define CAR_TAIL_R      170
#define CAR_TAIL_G      30
#define CAR_TAIL_B      28
#define CAR_TYRE_R      26
#define CAR_TYRE_G      26
#define CAR_TYRE_B      30
#define CAR_HUB_R       196
#define CAR_HUB_G       198
#define CAR_HUB_B       204
#define CAR_ARCH_R      96
#define CAR_ARCH_G      22
#define CAR_ARCH_B      22
#define CAR_WHEEL_R     0.31f   /* axle height = wheel radius: tyres touch y=0 exactly */
#define CAR_AXLE_Z      1.30f   /* wheelbase half-length */

/* City-branch ground tiling (film_street_city.c): the 70x70 m pavement is drawn in 10 m tiles
   because one huge quad straddling the eye plane is rejected whole by the rasteriser. */
#define FC_GROUND_TILE  10.0f   /* pavement tile size and step */
#define FC_GROUND_HALF  35.0f   /* pavement extent: -35..35 on both axes */
#define CITY_SIGN_HALF  0.40f   /* square sign half-size (film_street_city) */
#define CITY_SQ_HALF    0.52f   /* street-square half-size (film_street_city) */
#define FS_BP_CH        3       /* blueprint texture stride (film_street) */
#define FS_BP_W         64      /* blueprint texture width/height (film_street) */

#endif /* FILM_STREET_LOCAL_H */
