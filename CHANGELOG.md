# Changelog

## Competitive training controls and drills

- Preserved the original two-slot controls layout and enabled shared key or mouse bindings across different actions, including Use Spike and abilities. Individual clearing and settings persistence remain compatible.
- Replaced the former 99 site-focused drills with 179 competitive drills across nine installed maps: 103 attack and 76 defense.
- Added site entry, elevated/off-angle clearing, flank and rotation scenarios, post-plant, defensive holds, retakes, and mid control. Added dedicated A Lobby on Breeze and C Lobby on Lotus.
- Validated all 179 files with the native parser and shareable code round-trip; checked candidate spawn clearance and floor, path segments, and peek routes against installed map geometry.
- Enabled Unicode-entry test executables under MinGW so the Windows test suite builds.
- Verified shared middle-click input for multiple actions, including Use Spike and an ability, and individual clearing/reassignment.
- Fixed the drill launch waiting for full-map navigation on large maps. The app now builds a bounded, time-limited local graph if the complete graph is not ready, prioritizes spawn marks, and cancels the background graph when closing or changing maps. Haven A attack and defense were verified in the Windows runtime.
