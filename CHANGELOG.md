# Changelog

## Competitive training controls and drills

- Preserved the original two-slot controls layout and enabled shared key or mouse bindings across different actions, including Use Spike and abilities. Individual clearing and settings persistence remain compatible.
- Replaced the former 99 site-focused drills with 179 competitive drills across nine installed maps: 103 attack and 76 defense.
- Added site entry, elevated/off-angle clearing, flank and rotation scenarios, post-plant, defensive holds, retakes, and mid control. Added dedicated A Lobby on Breeze and C Lobby on Lotus.
- Validated all 179 files with the native parser and shareable code round-trip; checked candidate spawn clearance and floor, path segments, and peek routes against installed map geometry.
- Enabled Unicode-entry test executables under MinGW so the Windows test suite builds.
- Verified shared middle-click input for multiple actions, including Use Spike and an ability, and individual clearing/reassignment.
- Fixed the drill launch waiting for full-map navigation on large maps. The app now builds a bounded, time-limited local graph if the complete graph is not ready, prioritizes spawn marks, and cancels the background graph when closing or changing maps. Haven A attack and defense were verified in the Windows runtime.

## Site corners and 1v5 retakes

- Replaced the rushing defense drills with 60 1v5 clutch retakes: three start approaches per bombsite, five enemies holding randomized post-plant angles, planted spike, no infinite respawns.
- Added 40 dedicated bombsite-corner and entrance-angle attack drills and refocused existing entry-clear drills around site cover and chokes. Total: 203 drills (143 attack, 60 defense) across nine maps.
- Validated the 203 drill files and codes, candidate floor/clearance checks, and the finite five-enemy defense behavior.
- Bounded spike-route and post searches so a disconnected or distant candidate position cannot hold up retake startup; Haven B 1v5 verified in the Windows runtime.

## Balanced 1v5 retake placements

- Authored and validated 22 bombsite-core and 12 nearby support marks per retake (34 candidate marks total). The runtime draws exactly three or four core enemies and one or two nearby support enemies each round. It no longer prefers hidden positions over visible site angles in these specific drills.
- Recalibrated the core positions using the installed map geometry and nearby floor levels, limited support marks to the immediate site area, and added an automated 40-round test of the allocation.
- Added VALDRILL2 balanced retake metadata in the native code format; the previous VALDRILL1 attack codes remain unchanged.

## Protected drill starts

- Rechecked every initial enemy mark in all 203 drills against installed map geometry and moved player starts or replaced exposed marks as needed. All 7,600 candidate marks and fixed retake site/support counts were preserved.
- Separated the post-plant player start from the planted spike and varied initial bot yaw rather than targeting the exact spawn.
- Rebuilt and round-trip validated all 203 import codes.

## Structure off-angles

- Added 1678 candidate placements on validated elevated structures, including box tops and raised platforms. 1811 total structure-marked positions across 180 drills, spanning all nine maps and 20 bombsites. All previous 7,600 candidate marks and protected starts remain.
- Attack draws favor one structure angle most rounds, and always select one in dedicated elevated drills when available. Balanced 1v5 retakes favor structure positions without changing the three/four site and one/two support allocation.
- Added VALDRILL3 structure metadata with version 1 and 2 compatibility; tested native round-trip, attack draw and defense allocation.

## Corrected post-plant scenarios

- Re-authored all 20 attacker-side post-plant scenarios so the spike is planted on the site, the player starts nearby in cover, and five enemy defenders start outside the site on retake approaches. No initial box-top or site-center enemy marks in post-plants.
- Kept every non-post-plant drill byte-for-byte intact, including the 60 1v5 retakes.
- Added optional test seed and bot-rank parameters for repeatable real-bot spawn regression tests.

## Varied player entrances and drill progression

- Added 298 validated entrance choices across 60 retakes (4–5 per drill); player position and enemy selection reproduce on same-seed retry and vary without immediately repeating the last player entrance on new rounds. Enemy marks, site/support targets, and all 143 attack drills remain unchanged.
- Added VALDRILL4 alternate-start metadata and round-trip compatibility with older drill codes.
- Added Next Drill (same map and same side), Random Map + Drill (other map, same side), a three-second circular auto-advance countdown, pause/resume and a selectable off/same-map/random-map mode with configurable delay. Added a configurable F3 shortcut for agent selection.

## Sova practice ability kit

- Implemented a second offline ability kit: controllable Owl Drone, chargeable Shock and Recon Bolts with up to two bounces, and Hunter's Fury.
- Added a tested practice-effects layer that resolves line-of-sight recon marks, radial shock damage and virtual beam hits against existing bot health, including wall occlusion rules and score/kill updates.
- Added temporary HUD labels, flight markers, drone camera/controls, and cooldown and charge feedback. The original Jett kit remains unchanged.
- Sova's first-person ability models, original sound animations, and bots attacking deployed utility are not yet implemented; this is a functional training implementation, not a complete 1:1 recreation of the live game.
## Raze and Omen practice ability kits

- Added Raze's deployable bot, blast-pack movement, cluster grenades, and Showstopper projectile, with virtual bot damage and signature recharge.
- Added Omen's floor-checked aim-selected teleports, through-cover nearsight, and persistent Dark Cover which is opaque in the renderer and blocks bot sight.
- Added unit tests for casts, charge consumption and recharge, teleport destination/cancellation, nearsight, Raze movement and burst effects. These are practice approximations; the original tactical-map UI, animation/audio archives and destructible utility are not included.
