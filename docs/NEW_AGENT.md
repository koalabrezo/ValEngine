# Adding an agent

Jett is the example to follow. An agent is one class of rules, one list of what is seen and heard, and its icons. The keys, the bar of
abilities, the movement, the smokes, the bots and the narration already serve any agent.

**The goal is training, so every number comes from the game.** Nothing is adjusted by feel, and what is
a choice of ours is written down as one, in the code.

## 1. Read everything before writing code

Most of the work is finding out how the game does it. Each ability is a few files, in the folder of the agent, which has an internal
name (Jett is `Wushu`): `extractor find Characters/<name>/S0/` lists them.

| File | What it says | How to read it |
| --- | --- | --- |
| `Ability_<Agent>_<slot>_...` | charges, times of each state, what it takes from the hands, damage, clips | `json`, `logic` |
| the `Comp_`, `Buff` and `Projectile_` it mentions | forces, curves, speed, gravity, size, duration | `json`, `logic` |
| `FXC_...` | which effect and sound starts and ends, when, and what changes the sound | `logic` |
| `EffectAbilityVOComponent` in the `FXC_` | what the agent says, its priority and delay | `json` |
| particle systems in `VFX/` | each emitter, module by module | `json`, then `effect.py` |
| materials | whether it is opaque, two-sided, lit, and its math | `expressions` |
| `FP_<Agent>_...` and the animation program | clips of the hands, and what moves them while they hold something | `nodes`, `curves` |
| widgets in `UI/InGame/HUD` | sizes and states of what is on the screen | `widget` |
| sound events | the voices, volumes, loops and what bends them | `tree`, `listen` |

The slot in a file name is not always the key: the smoke of Jett is `Ability_4` and its effects are in `Ability_C`.

```powershell
$x = 'tools/extractor/bin/Release/net10.0/extractor.exe'
& $x logic /Game/Characters/Wushu/S0/Ability_4/FXC_Wushu_4_SmokeProjectile | python tools/study/logic.py
& $x json /Game/<effect> | Out-File effect.json -Encoding utf8; python tools/study/effect.py effect.json <emitter>
```

Write the answers to these before the first line of code:

- Charges, and what gives each one back: the round, kills, time.
- For each ability: seconds to get ready, until it acts, until the weapon is back, and how long it lasts.
- What can interrupt what. Try every pair in both orders: this is where players combine them.
- What happens when the key is held, pressed too soon, or released.
- What happens to all of it on death, on a new round and on a weapon change in the middle.
- Whether it changes the movement, the sight (and from the inside), the sound, the life, or the accuracy.

## 2. Write it

1. **Rules:** `src/game/abilities/<agent>.{h,cpp}`, a class derived from `AbilityKit`, without video or sound, added to `val_rules` in
   `CMakeLists.txt` and to `kitOf`. `push` only asks for forces; `step` changes things and says what happened with the name of an event.
   Test it in `tests/abilities_tests.cpp`: distances, heights, times, charges and every pair of abilities.
2. **What is seen and heard:** an `AbilitySet` in `tools/extractor/Weapons/Weapon.Abilities.cs`, with the same names of events, chosen in
   `Weapon.Abilities`. `extractor abilities <name> build/data/<Agent>.abilities` writes the file the kit names in `file()`.
   A change of its format changes the four letters at its start, here and in `AbilityView::kVersion`.
3. **Icons:** lines `ability:<name>:<0-3>` in `tools/extractor/Hud/Hud.cs`, from `Abilities/assets/ShippingIcons`: `NormalNew` has the old
   ones. Also `kill:<Agent>:<key>` for what kills, and `prompt:<name>:<key>:<0|1>` if the mouse buttons do something with it in the hand.
4. **Installation:** the line of its file in `src/app/setup.cpp`.
5. **Docs:** the agent and its keys in the README.

## Made for one agent so far

These are in shared files but only know one agent. Make each one general when the next agent needs it, and not before:

| Where | What |
| --- | --- |
| `ability_kit.cpp` | `SmokeCloud` has the size, the times and the curve of Jett's smoke |
| `ability_view.cpp` | `kInSmoke` is the fog inside hers (other smokes are hollow); without `AbilityKit::pose`, `holding` knows the clips `held` and `smoke` |
| `src/app/abilities.cpp` | the ring of Jett's burst; E as the ability that kills give back (`recharge`); the kill feed name of what hurts by standing near it is the agent of `shotCause` and `:C` |
| `Weapon.Abilities.cs` | the sound that depends on how many knives are left |
| `AbilityInput` | there is no second press with a target, such as a place on a map |
| `ability_view.cpp` | Jett's arms keep their first locomotion (pace-weighted idle, run and walk); only kits with `armsLocomotion` (Neon) use `arms_locomotion.h` |
| `ability_view.cpp` | `screenNumbers` knows three meshes in front of the camera by name: `concuss.border`, `concuss.blind` and `veil` (a wall's overlay) |
| `Renderer::post` | the only program of a post process material written is `Concuss_Post`'s |

Already general, since Neon: the damage, reach and kill feed name of the shots (`shotDamage`, `shotRange`, `shotCause`); the events bots
hear (`AbilityEvent::loud`); blasts that daze the bots (`blasts`); walls that only hide (`screens`, checked by `World::sees`); damage per
second near something (`harm`, bots only); how the weapon comes back (`draw`); a fuel shown on the game's own fuel gauge (`fuel`,
`fuel_gauge.h`); where an effect in the world faces (`AbilityEvent::way`) and an effect taken away at once (a `!` before a name in
`Ends`); the pose of the hands (`pose`); the arms, read from the agent's own folder, and a set without anything held besides them;
walls made while playing along a line on the floor (`AbilityKit::walls`, `wall_mesh.h`), drawn with the game's own materials, whose
shape and numbers come from the `AbilityWall` of the agent in `Weapon.Abilities.cs`: the numbers the rules change (`open`, `dissolve`,
`tell`, `way`) are found in each material by the extractor, which warns when a material does not have one; a beam
(`AbilityBeam` in `Weapon.Abilities.cs`, `ability_beam.h`) that stretches from a bone of the arms to where the view meets a wall or a
bot, passing its start, end and fuel to the materials through the game's Material Parameter Collection, with a world effect at the end
every so often and another effect while in the air; effects on a bone of the arms or on the beam (point `Beam`); and the world effect a
shot leaves on a wall (`shotImpact`, `AbilityImpact`), sized by the distance curve of its `FXC_`; and how the arms go on moving under
any pose (`arms_locomotion.h`, turned on by `AbilityKit::armsLocomotion`), the locomotion layer of `FP_Core_AnimGraph` read from the
asset: its machines `Idle` (Idle, CrouchIdle), `Movement` (Idle, Walk, Run, CrouchWalk, null, through a conduit), `Jump` (null, Jump,
JumpLand) and `CrouchTransitions`, with the rules to leave each state (`MovementState` is the game's `EAresShooterAnimMovementState`;
the two ways out of a jump are `bIsJumping` negated by their copy records), their HermiteCubic crossfades (0.3 s through the conduit,
jump 0.2, landing in 0.1 and out in 0.5 when less than 0.01 s is left, or 0.4 s above 150 uu/s, idle to crouched 0.2), the idle and the
movement additives across `SmoothedMovementAdditiveAlpha` (eased at 6 while crouching changes) with the jump added over them, walk, run
and crouch walk repeating at `TempMovementSpeedModifier` (not at the player's speed), and the alphas of the layer over the pose
(`1 - 0.6 GunKickBackAlpha - Additive_DisableCurve`) and of the two aim offsets. And what the rules do to the player's own eyes
(`AbilityKit::sight`, `AbilitySight`): being concussed (`concussion.h`, the same for every character: the requests of
`Comp_Actor_Concussable`, its level, the curves of `Buff_Global_Concuss` and of `FXC_Global_ConcussedWavy_Prototype` and the oscillation
of `CameraShake_Global_Concussed`), which the app turns into speed, fire rate, no zoom and a shake of the view (not of the aim); meshes
in front of the camera whose material numbers follow the rules (`AbilityScreen` in `Weapon.Abilities.cs`, dials found as for the walls,
a number moved by two axes of a color takes both); and a post process material of the game after the tone curve (`AbilityPost`,
`Renderer::post`). Any agent whose kit writes `sight` and whose set appends `ConcussEvents`, `ConcussEffects`, `ConcussScreens` and
`ConcussPosts` shows a concussion.

Things that are aimed on the map, turrets and traps do not exist yet. They are new pieces, and it is worth choosing the next agent knowing
that one who smokes or moves costs much less than one who builds.

## Neon: what is still open

- The strafe limit of High Gear (`ForceModule_Sprinter_E_StrafeReduction`) is left out.
- The player's own concussion: `SpreadRecoveryModifier` and `DashSpeedMultiplier` (0.5) of `Buff_Global_Concuss` are not applied (the
  native code that reads them is not decompiled, and whether the slide is a dash is not known); `MovementSlow` is taken as 1 + its value
  times the speed (our reading); `MinimapBlinded` has no minimap. The shake has no roll (the camera has none); `EOO_OffsetMax` is read as
  the peak (pi / 2) and the random start of the yaw is 0. The game ticks the requests every 0.2 s on the server; here they end exactly.
- The blindness inside Fast Lane (`FXC_Sprinter_4_Tunnel_Blind`): `WallMesh.DistanceToWall` is native and not decompiled (its arguments
  0.5, (200, 0) and 0 are not used); our reading is the flat distance from the eye to the opened part of each side, plus the height
  outside it. The player takes no wall damage, so the HUD overlay of `FXC_Sprinter_ShockDamage_Feedback` (`Sprinter_Damage_Overlays_Inst`)
  does not show.
- The meshes in front of the camera are drawn over the hands and everything else, through the hands' lens (our choice: the game sorts them
  with the rest of what is translucent); only the first material of each is moved. Their place and look are to be checked by eye.
- Fast Lane hurts only the bots and the wall goes level at the height of the eyes whatever the pitch. What is seen of it: the dart
  (`Projectile_Neon_C_Tunnel_Cosmetic`, 6000 uu/s, its particle and the two legs), its hit on a wall (`FXC_Sprinter_4_ProjectileImpact`),
  the floor marks (`Sprinter_C_GroundDecals`, every other point, laid at 15000 uu/s, stopped 0.05 s after the end and taken with the
  actor 2.5 s after it), `Sprinter_C_Dolorean` at the start, and the walls: a mesh made along the points of each side
  (`WallHeight` 675, `MaskedTopOffset` 325, `MaskedSideOffset` 75, `ClientNumSubdivisions` 2), drawn from 0.4 s with
  `Sprinter_4_wallnew_Inst_Ally_Opaque` inside and `Sprinter_4_wallnew_Inst_Ally` on the border, which open along the line by
  themselves (`SpawnTime`, `OpenDistancePerSecond` = `WallOpenSpeed` 15000, `IsOpening` 1, `PointDuration` 0.5), and from the end are
  all the masked one and dissolve by `DissolveEnd` (CurveFloat_0 in `DissolveTime` 2) until the actor goes. Still missing:
  - `WallMesh` is built by the game's code: what its materials read from each vertex comes from their programs (see `wall_mesh.h`),
    but the horizontal texture coordinate, where the opaque part ends, and `MaxWallHeightOffset` 5000 (not used) are ours or unknown.
    The dissolve here runs along the wall in about 1 s on a short lane; the game's is to be compared by eye.
  - The telegraph: `EndTelegraphTimeline` sets `Opacity Layer 4 UVScale Offset V`, which neither wall material has, so nothing changes
    on the walls; the rules still give it, and it is passed if a later build adds it.
  - `Sprinter_C_Dolorean` draws its beams between `StartPositionL/R` and `EndPositionL/R` of its materials and of
    `Sprinter_C_WallPositionParameters`; the engine does not pass them, so where its beams go is to be checked by eye.
  - The floor marks fade by their `Decal_Alpha` (CurveFloat_1) in the game; here they only stop and then go.
  - The dart's first-person offset comes up at a steady pace: the logic of `Comp_Projectile_CosmeticProjectileOffset` is not read.
- The first-person casts, the Relay Bolt projectile, windup and blast, the slide and the Overdrive effects come from the game's VFX
  files; where each one sits is still to be checked by eye against the game.
- The beam has no error while moving (`JumpMovementErrorCurve_SprinterGun`).
- Overdrive has no gun model to hold: `Gun_Sprinter_X_HeavyLightningGun_Production` has neither `WeaponMesh1P` nor `WeaponMesh3P`
  (both null); its only mesh is a hidden HMG screen and its `GunAnims1P` are HMG leftovers. The game attaches the beam
  (`FXC_Sprinter_X_Beam_Ability`) to the arms at `R_WeaponPoint`, and so does the engine; the tracers leave from there too (our choice,
  as there is no muzzle).
- What the beam leaves out: the trace does not skip allied walls (`IgnoreAllyWallPenetrationComponent`); the `Ammo` instance parameter
  of `Sprinter_X_1P_MuzzleFlash01` is not passed (the materials' `Ammo` in the collection is); the start and the particle are placed
  from the last frame's arms, through the weapon lens (`onScreen`); `FXC_Sprinter_X_CharacterImpact` (a hit on a body) is not read.
  The data has no effect for an empty tank besides the events.
- Her voice lines (`Play_VO_Sprinter_E04_*`): the events are found, but the audio files they name are not in the installed game's
  `WwiseAudio/Media` folders nor in its banks (the same happens to Jett's lines), so the reader gets no audio from them.
- High Gear speeds up the acceleration with the run (x1.35): without it the friction of this movement stops the run at 774 uu/s.
- The arms' locomotion (`arms_locomotion.h`): the program's rules are read, but what the game's native code feeds it
  (`UAnimationStateComponent`, not decompiled: see the notes of the binary) is ours: `MovementState` from the ground, crouching, walking
  and the share of the speed above 0.02; `bIsJumping` is being off the ground; `MovementAdditiveAlpha` eases towards 1 while going at
  speed 6; `TempMovementSpeedModifier` is 1, its value in the program. Also left out: `CrouchTransitions` (the crouch in and stand up
  clips are the slide's, played by its event), the curves of the clips (only `FP_Sprinter_S0_E_Equip_Montage` has one,
  `Additive_DisableCurve`, which would turn the locomotion off while High Gear comes out), the crossfade of a slot when the pose
  changes (`AnimSlotBlendTime1P`, native), and the camera layer on `Root` (its weight is `CameraMotion_DisableCurve` times the speed /
  100, and no clip has that curve). A crossfade that interrupts another starts from the weights it finds, where the game keeps a stack.

## What went wrong with Jett

- **Invented or old art.** Icons, sizes and states of the HUD come from the widgets in use, never from memory.
- **A fixed sound where the game has a changing one.** An event is often several voices, with an entrance, a loop and an end, and the
  `FXC_` bends them with speed, turning or what is left. Read the whole tree.
- **Charges that came back by themselves.** Follow the match. Practice without limits is the option "Infinite Abilities".
- **One order worked and the other did not** (updraft then dash, dash then updraft). Each force has its own clock and goes on when
  the hands change.
- **Hands that floated.** With something in the hands they also need the additive clips of running, jumping and landing, and the pull of the camera.
  An additive of type 1 turns in the space of the model (`clip_pose.h`).
- **Artifacts that only last a frame.** They depend on the frame rate: try `VAL_DT` of `.0042`, `.0071` and `.0083`, while moving and looking
  around, and `VAL_FX_HIDE=!<emitter>` to see one emitter at a time. The cause was always in how every effect is drawn, so the fix is general.
- **Options that spoke only of her.** A text in the menu has to serve any agent.
- **Old rules that did not know abilities exist.** Go through the settings (Auto-Equip), the scoreboard, the narration, the kill feed, the drills and
  the bots, and ask of each one what the ability changes there.

## 3. Check it before delivering

Follow [Testing](TESTING.md), with the name of the agent in `VAL_HANDS`. `VAL_KEYS` presses the keys (C 67, Q 81, E 69, X 88) and
`tools/study/sheet.ps1` puts the images of a run on a single page.

- [ ] Each ability alone, every pair in both orders, and in the air
- [ ] With and without "Infinite Abilities", down to zero charges, and the ultimate again after it ends
- [ ] The weapon that comes back: both choices of Auto-Equip, and a weapon asked for in the middle
- [ ] Each effect from the outside, from the inside, at its start and at its end
- [ ] What it says, with the narration on and off
- [ ] Bar of abilities, top bar with the ultimate ready and in use, kill feed
- [ ] Bots: what they see, hear and shoot
- [ ] Another agent, without abilities, still plays as before
