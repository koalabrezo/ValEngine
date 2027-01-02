ValEngine - Competitive site, entry and 1v5 retake drills

203 drills across nine installed competitive maps: 143 attack and 60 defense. All 20 bombsites have three 1v5 retakes and dedicated tight-corner and entrance-angle attack drills.
9,153 candidate bot placements across the pack (some are reused between profiles).
All defense drills in this pack are 1v5 clutches: the spike starts planted, five enemies spawn at the start: three or four among at least 22 site-core positions and one or two among at least 12 nearby support positions per scenario (such as close entrances, elevated angles or the immediate back of site). There are no marching paths and no infinite respawns. Clear the bombsite and defuse to win. Each retake now draws from 4–5 protected player entrances (298 total across the 60 retakes). The same seed reproduces the player and enemy starting marks; a new seed or new round does not repeat the immediately previous entrance.
Attack includes tight bombsite corners, entrance angles, entry clearing, vertical and off-angle practice, rotations, post-plant and mid control.
Candidate starts are checked against the map geometry to avoid direct initial lines of sight. Post-plant player starts are separate from the planted spike, and bots have varied initial viewing angles instead of all facing an exact player spawn. The 1v5 allocation is preserved. All 20 attacker post-plant scenarios now place defenders outside the controlled site along defender-side retake routes rather than inside or on structures over the planted spike. The player begins separately in cover, while defenders approach naturally.
1,685 structure-marked positions remain in entry and clutch drills across all 20 bombsites; post-plants deliberately do not draw site perches. The runtime gives these marked off-angles frequent draws; dedicated elevated drills draw one every round where a valid mark exists.

Install: back up your current drills directory, then copy the .drill files in this folder's drills subdirectory into ValEngine/drills/.
Alternatively, import one code at a time from Codes.txt through the main menu. Retakes with alternate player entrances use VALDRILL4 codes. Structure marks use VALDRILL3; earlier versions remain supported by the updated executable. Select the map, attack/defense and region.

Map / attack / 1v5 defense / total:
Abyss / 15 / 6 / 21
Ascent / 15 / 6 / 21
Bind / 12 / 6 / 18
Breeze / 16 / 6 / 22
Haven / 21 / 9 / 30
Icebox / 15 / 6 / 21
Lotus / 19 / 9 / 28
Pearl / 15 / 6 / 21
Sunset / 15 / 6 / 21

Validation: all drill files pass the native parser and share-code round-trip. Candidate spawns were checked for a floor, standing clearance and initial player cover; corner and entrance selection uses the installed map geometry. The pack contains drill definitions only; no game assets, keys or mappings are included.
