# Prefire trainer

This is the first Yprac-inspired feature planned for the ValEngine fork.

## Goal

Add a repeatable, ordered prefire route for a selected VALORANT map and site. The player starts at a route spawn, clears one defensive angle at a time, and receives a run summary. This is separate from the existing randomized attack/defense drills: a prefire route must preserve its authored target order.

## Existing foundation

- `DrillPlan` and `DrillSpot` already represent map-relative player starts, bot positions, facing directions, weapons, cover exits and movement paths.
- `DrillEditor` already supports placing and adjusting those marks in the 3D map, undo, rehearsal and automatic saving.
- `AttackDrill` already owns bot setup, combat, round timing and scoring.
- Drill plans are stored as text files under the user's local drills folder; `drill_code.cpp` provides a versioned shareable representation.
- The project has a rules-only test library (`val_rules`) so route progression and scoring should be testable without rendering.

## Design principles

1. Keep the existing ValEngine modes and randomized drills working unchanged.
2. Do not copy Yprac code, map data, assets or branding. Implement original functionality inspired by the training workflow.
3. Keep route geometry and extracted VALORANT data local to the player. Never commit `.env`, `.usmap`, extracted `data/`, or other game-derived assets.
4. Make route order explicit and deterministic. Do not reuse the randomized `AttackDrill::begin()` selection as the route sequence.
5. Reuse existing bot, weapon, collision, HUD and editor systems wherever possible.

## Implementation phases

### Phase 1 — route data and rules

- Introduce a route definition with map, site, player start/yaw, ordered target marks and per-target bot settings.
- Add a rules-only route runner that advances only when the current target is cleared, tracks elapsed time, kills, missed shots and accuracy, and handles death/restart.
- Define deterministic behavior for targets that are hidden, exposed, crouched or use an authored movement path.
- Add unit tests for route order, target advancement, completion, failure and scoring.

### Phase 2 — in-game authoring

- Extend the existing drill editor with an ordered-route workflow: add target, insert/reorder target, remove target, set facing/weapon/peek behavior, and rehearse.
- Show the active target and route order clearly without obscuring the map.
- Save routes separately from legacy drill plans unless a backwards-compatible schema extension is demonstrably simpler.

### Phase 3 — player experience

- Add a Prefire entry to the training menu.
- Add route selection by map and site, difficulty, restart and results.
- Results should include completion time, hit accuracy, missed targets and per-target time.
- Keep the first release focused on static prefire positions; add randomized variants and more advanced peeks only after the base route is reliable.

### Phase 4 — route content

- Author the first route using positions placed in the local ValEngine editor on the user's extracted map.
- Start with one site and a short route, validate bot visibility and collision in-game, then expand to other sites/maps.
- Share route definitions without sharing extracted game assets.

## Acceptance criteria for the first playable route

- A route has a fixed, repeatable target order.
- Only the current target is active (or otherwise clearly designated) and clearing it advances the route.
- The route can be restarted immediately.
- The run ends cleanly on completion or player death.
- Results are deterministic under the project's fixed-step test harness.
- Existing randomized drills and saved drill files continue to load unchanged.
