# SHADER ORGANIZATION (CPU shading, no GPU)
Engine shades on CPU; "shaders" = module functions, organized by stage:
1. Geometry: wu_mesh, wu_raster, wu_space, wu_camera
2. Surface: wu_brdf, wu_shade, wu_tex, wu_cartoon (toon ramp), wu_ink (outlines)
3. Light: wu_light, wu_shadow, wu_shadow_map, wu_ao, wu_sky
4. Post: wu_post, wu_grade, wu_lut, wu_glow, wu_blur, wu_dof, wu_aa, wu_denoise
5. Sim/VFX: wu_particles, wu_sim, wu_cloth, wu_scatter, wu_proc, tools/wizard/wu_vfx.h
6. Character: wu_skin (bones/weights/autorig), wu_anim, wu_ik, tools/wizard/wu_weights.h, wu_walk.h
7. Direction: wu_film, wu_cut, wu_layout, wu_scene, tools/wizard/wu_timeline.h (boards/cues)
Rule: new shading code lands in its stage module; wizard tools graduate into src/ when proven.
