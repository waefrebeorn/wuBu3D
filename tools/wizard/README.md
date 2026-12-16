# tools/wizard — gap tools, C11, no deps
Build+test: `make check` (test_all + cast_test 143)
- wu_obj: OBJ/MTL ingest | wu_png: PNG decode, own inflate
- wu_level: level+spawns+ground | wu_place: ground-align/scale
- wu_walk: gait | wu_weights: skin weight repair
- wu_timeline: boards/cues/easing | wu_vfx: particles
- cast_test / shot / cartoon: verification + cartoon pipeline
Graduate into src/ one by one with tests (docs/REORG_PLAN.md).
