# Community drills for ValEngine 1.31.01

**420 corrected native drills across 13 maps.** This is the single current collection. The previous `bombsites-and-mid` collection is superseded; its original filenames are preserved in the corrected definitions under `legacy-maps/`, not duplicated.

| Folder | Native drills |
| --- | ---: |
| [legacy-maps](legacy-maps/) (nine existing maps, including 80 1v1–1v4 retakes) | 283 |
| [new-maps](new-maps/) (Summit, Split, Fracture, Corrode) | 137 |
| **Total** | **420** |

### Install

1. Ensure ValEngine 1.31.01 and the relevant maps are installed from your own game data.
2. Back up your current drills folder. Copy only the `.drill` files from both subfolders into the ValEngine drills folder, replacing matching pack filenames when updating. Do not delete any personal drills with different names.
3. Alternatively open [ImportCodes.tsv](ImportCodes.tsv), find a drill by its filename/map/title, and copy only its `import_code` field into ValEngine's drill importer.

[SHA256SUMS.txt](SHA256SUMS.txt) lists SHA-256 hashes using paths relative to this directory. For example, run `sha256sum -c SHA256SUMS.txt` from `community-drills/` with a compatible utility.

### Scope and validation

The collection covers attack entry and site clearing; mid, rotations and post-plant practice; and defense retakes with planted spike, varied protected starts, core site positions, nearby entrances and appropriate elevated/off-angle positions. The 80 additional smaller retakes contain 20 each for 1v1, 1v2, 1v3 and 1v4. Original 1v5 scenarios remain.

All 420 files passed native load and share-code round-trip tests. The V38 spike placement audit checked 248 preplanted markers against the authentic site volumes and ground traces; 136 markers across 16 distinct locations were corrected and validated, while 112 already-valid markers remained unchanged. The new hashes and import codes were regenerated from those corrected definitions. Geometry audits checked candidate floors, initial yaw/occlusion, route reachability, and protected alternate starts. Runtime captures confirmed live bot counts in selected drills on Abyss, Ascent, Haven and Lotus and one-bot retakes on all four new maps. These checks do not claim exhaustive visual or live gameplay verification for every combination.

No proprietary map files, game assets, game keys, extracted mappings, or compiled executables are included.
