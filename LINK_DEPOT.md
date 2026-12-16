# LINK DEPOT — models & levels (links only, we do not distribute models)

Rule: this repo holds LINKS and original stand-ins only. Real ripped models are
downloaded locally by each agent for cartoon production and never committed,
never redistributed. Catalog: assets/cast_catalog.txt (143 rows), CAST_TOP100.md.

## Character model sources (PS2 era or below)
- The Models Resource: https://models.spriters-resource.com/ (PS2/PS1/N64/GC sections;
  ZIP with dae+mtl+obj+png per asset, e.g. playstation_2/yakuza2/)
- Spriters Resource (sprites/textures): https://www.spriters-resource.com/
- Textures Resource: https://www.textures-resource.com/
- VG Resource forums / model requests: https://www.vg-resource.com/
- Internet Archive game model collections: https://archive.org/details/softwarelibrary
- Sketchfab (fan models, check licence per model): https://sketchfab.com/
- OpenGameArt (CC0/CC-BY originals): https://opengameart.org/

## Meme / viral 2026 cast sources
- Sketchfab search (baby Shrek, brainrot, Skibidi, Italian brainrot): https://sketchfab.com/search
- Models Resource (Shrek games, PS2): https://models.spriters-resource.com/playstation_2/
- Know Your Meme (provenance/trend check): https://knowyourmeme.com/

## Recognizable simple levels (load targets)
- Green Hill Zone (Sonic), Bob-omb Battlefield (Mario 64), Kokiri Forest (OoT),
  Peach's Castle, Delfino Plaza (GC), Grove Street (GTA SA PS2), Kamurocho (Yakuza PS2),
  Midgar Sector 7 (FF7 PS1), Raccoon City streets (RE2), Hyrule Field, Whomp's Fortress.
- Level model sources: Models Resource stage sections per game; VGMaps for layouts:
  https://www.vgmaps.com/

## Gaps -> C11 tools to build (our principles: C11, no deps, measured)
1. obj/dae ingest -> engine mesh (vertex colors, MTL diffuse, PNG decode) [check src/ first]
2. Skeleton/skinning for DAE rigs; retarget simple walk/idle cycles
3. Level loader: static mesh + collision proxy + spawn markers
4. Cast placer: catalog row -> stand-in or downloaded model, scale/ground align
5. Cartoon shot runner: cast + level + script -> frames, thread-deterministic

## Local use
Download to a gitignored local folder (e.g. ~/wubu-models-local/), never commit.
Document per-model source URL + date in the local folder's SOURCES.txt.
