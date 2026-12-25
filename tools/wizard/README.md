# tools/wizard — gap tools, C11, no deps
Build+test: `make check` (test_all + cast_test 143)
- wu_obj: OBJ/MTL ingest (vt uv, map_Kd paths) | wu_png: PNG decode, own inflate
- wu_texsample: nearest/bilinear + map_Kd bridge (wu_obj_load_textures, wu_tri_rgb)
- wu_level: level+spawns+ground | wu_place: catalog row->model (local wins,
  stand-in fallback) + place at spawn (catalog scale, heading, ground y)
- wu_walk: gait | wu_weights: skin weight repair
- wu_timeline: boards/cues/easing | wu_vfx: particles
- cast_test / shot / cartoon: verification + cartoon pipeline
Graduate into src/ one by one with tests (docs/REORG_PLAN.md).
