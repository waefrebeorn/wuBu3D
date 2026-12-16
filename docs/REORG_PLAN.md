# PROJECT REORGANIZATION (proposed, non-destructive)
- src/ engine modules by stage (see SHADER_ORG.md); tests stay wu_tests_*
- tools/wizard/ gap tools (obj/png/level/placer/gait/weights/timeline/vfx/shot/cast_test)
  graduate to src/ one by one with tests, never bulk-move
- assets/ stand-ins + catalog only; downloads local, links in LINK_DEPOT.md
- docs/ relay (MUSE_RELAY.md), gift (WIZARD_GIFT.md), gap ledger (ENGINE_GAPS.md)
- Media: HF only. GitHub text only. No exceptions.
