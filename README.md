<div align="center">

<img src="assets/logo.png" width="160" alt="ValEngine">

# ValEngine (Private Rooms Multiplayer Fork — MP-02)

[简体中文](README.zh-CN.md)

Community multiplayer fork of [koalabrezo/ValEngine](https://github.com/koalabrezo/ValEngine) adding 128 Hz **Private Rooms PvP** on top of ValEngine **1.31.01** (including Deathmatch, Lua mods, HRTF 3D audio, and French/ES/PT-BR/ZH-CN languages; built on the initial `feat/private-rooms` work from [xFallinDevil/ValEngine](https://github.com/xFallinDevil/ValEngine)).

[![Version](https://img.shields.io/github/v/release/Shizub/ValEngine?label=release&color=ff4655)](https://github.com/Shizub/ValEngine/releases/latest)
[![Downloads](https://img.shields.io/github/downloads/Shizub/ValEngine/total?label=downloads&color=ff4655)](https://github.com/Shizub/ValEngine/releases)
[![Check](https://github.com/Shizub/ValEngine/actions/workflows/check.yml/badge.svg?branch=private-rooms)](https://github.com/Shizub/ValEngine/actions/workflows/check.yml)
[![License](https://img.shields.io/github/license/Shizub/ValEngine?color=lightgrey)](LICENSE)

**[Download MP-02](https://github.com/Shizub/ValEngine/releases/latest)** · **[Upstream ValEngine](https://github.com/koalabrezo/ValEngine)**

<img src="assets/screenshot.jpg" width="900" alt="Jett holding the gold Forsaken Operator on Ascent, with an enemy ahead">

</div>

Models, sounds and stats are read from the game installed on your computer. The game itself is never changed or opened, and nothing of
it is distributed here.

ValEngine is a free project made by fans. It is not affiliated with Riot Games nor endorsed by it. VALORANT and everything read from it belong to
Riot Games.

## Private Rooms Multiplayer (MP-02)

Private PvP Deathmatch for up to 10 friends on any extracted ValEngine map, without touching any solo modes:

- **128 Hz adaptive netcode:** smooth interpolated movement over an adaptive jitter buffer, plus a reliable ordered channel for shots, kills, chat, player info, and room settings (protocol v2).
- **Full third-person sync:** real horizontal and vertical aim, run/crouch/death animations, spatialized agent footsteps, weapon display (including melee/knives hiding guns), muzzle flashes, and each player's chosen agent.
- **Synced Jett abilities:** Cloudburst smokes (in-flight trajectory, synchronized bloom, close telegraph, inside-smoke fog, and nameplate occlusion), Updraft, Tailwind dash, Glide, and Blade Storm floating knives/throws with spatialized sounds.
- **Shared Deathmatch match state:** authoritative host kill tracking, shared killfeed with player names and streak flame, multi-player **Tab** scoreboard (agent portraits, K/D, streak, weapon, ping), always-visible top-right Ping indicator, smart respawn farthest from living opponents, and `/reset`.
- **Wall-vision control:** seeing players through walls and solo hitboxes are **off by default** in private rooms. The host can toggle **See Players Through Walls** live in `Esc -> Private Room` or via `/walls on` / `/walls off`.
- **Direct connect + UPnP fix:** share `VAL-...` room codes over LAN, VPN (e.g. Radmin VPN), UPnP (with multi-device SSDP discovery so local bridges like Philips Hue do not shadow the router), or manual UDP port forwarding (`27777`).

> **Privacy note:** `VAL-...` room codes encode the host's IP address and UDP port. Share them privately with friends only.

### Hosting and joining

1. Everyone opens the same map in **Play -> Maps** (for example **Ascent**) and uses the same **MP-02** build.
2. In **Play -> Private Room**, set your display name. Only one player (the host) clicks **Create Room**.
   - **LAN or VPN:** leave **Internet via UPnP** off and send the `VAL-...` code (or `ip:27777`).
   - **Internet without VPN:** enable **Internet via UPnP** on the host PC before clicking **Create Room** (or forward **UDP 27777** on your router and allow `ValEngine.exe` in Windows Firewall), wait a few seconds for the Internet code, then click **Copy Code** in `Esc -> Private Room`.
3. Friends paste the code into **Room Code or IP** and click **Paste & Join**.

### Room chat commands

`/host [port]` · `/join <code|ip:port>` · `/leave` · `/code` · `/name <nick>` · `/players` · `/reset` (host) · `/walls [on|off]` (host) · `/help`

## Play

You need 64-bit Windows 10 or 11 and VALORANT installed.

1. Download `ValEngine-MP-02-Installer.exe` from the [latest release](https://github.com/Shizub/ValEngine/releases/latest) (it works on a fresh empty folder or directly updates an existing ValEngine folder while keeping your settings, skins, `.env`, and `local/valorant.usmap` with one-click Restore).
2. If installing fresh, copy `.env.example` to `.env` and fill in the key of your installed game version, and place your type mappings in `local/valorant.usmap`. This project does not provide either, and some game updates change them.
3. Open `ValEngine.exe`.

The first time, the game reads the maps, the weapons and the sounds from your VALORANT before it opens, which takes a few
minutes: the screen shows what is being read and what went wrong, if anything. The agents, the voices and the banners keep being read
while you play, with a line in the chat until they are ready.

### Updates

When the game opens it asks GitHub whether there is a new version, and says so in the main menu and in the Esc menu. Nothing is downloaded or installed
until you press **Update**: then it is downloaded, checked and opened in the place of the old one. Your settings, drills, songs, chosen skins, key and
mappings stay as they are, and if the new version does not open, the previous one comes back.

What is read from VALORANT is not read all over again: each version knows which of those files it changed, and only these are read again, while
you play with the ones you had.

The application is not signed, so Windows may warn about it. To know that a file came from here, compare its SHA-256 with `SHA256SUMS.txt` in the release, in PowerShell:

```powershell
Get-FileHash ValEngine-MP-02-Installer.exe
```

## In the game

ValEngine starts in English. To use Brazilian Portuguese, Spanish, French or Simplified Chinese, choose
**General → Language**. The change is immediate and is kept. What is not translated yet shows in English:
[anyone can complete a language or add one](docs/TRANSLATING.md).
See [Testing](docs/TESTING.md#interface-languages) for font support and language checks.

To try the interface without game files, run `play\ValEngine.exe --preview`. Press Esc to move between the settings
and the built-in room. This mode uses a separate settings file and has no weapons, skins, bots or imported maps.

In **Collection**, open a weapon or Melee and type part of a skin or variant name. With Simplified Chinese text
installed in VALORANT, either UI language accepts Chinese characters, English, pinyin and initials. Combine terms
with spaces to find a specific colour. Search only changes the preview. Equip or double-click to change the loadout.

Extra labels are read locally in the background. The original name stays available when a translation is missing.
Pinyin is optional and uses the transliterator supplied by Windows ICU in the reader.

B opens the buy menu, which changes the weapon and lets you keep walking, and Esc the menu with everything else: the match, the Collection, where the
skins are chosen, and the settings. The chat, on the left, says what is being read, how each round went and what went
wrong; Enter opens it, with everything said so far, and the mouse wheel scrolls it. With "Show Chat" or
"Show HUD" off no message comes up, but Enter still opens it. `data/chat.log` keeps all of it.

If you play VALORANT on this PC, **General → Import from VALORANT** copies your sensitivity, crosshairs, keys and the other settings both games
have. It only reads the files of the game, and asks before replacing yours.

The mouse wheel changes the weapon, as the game comes: up for the next one, down for the previous one, and it stops at the knife and at the primary
weapon. **Controls → Equipment** has both keys and the option to go around. If your wheel already did something when you updated, it stays that way.

**Video → Stats → Shooting Error** shows how far from the crosshair each shot could go, as in the game: in numbers, in a graph with the part of the
weapon in yellow and the part of your movement in blue, or both.

In the rhythm mode you shoot orbs that follow a music video. The menu creates a song from any MP4 and opens its editor; the songs
are saved in `beatmaps/`, and the ones put there by hand show up in the list ([file format](docs/BEATMAPS.md)).

Ascent comes with the first reading. The other maps of the game are in the main menu too: choose one and press "Add map" to read it from your VALORANT.

A map also has a deathmatch: you against 13 bots, each one for itself, until somebody gets to the number of kills you choose (40, as in the game).
The rank you choose says how well the bots fight and which weapons they bring. Ammo runs out: a kill gives some back, and
whoever dies leaves a pack on the floor that fills your life and ammo.

A map has drills: rounds in one part of it, which the main menu lists by side, attack or defense, and by bomb site. F5 starts one again.

You make them yourself: choose "Walk the map" in the main menu, and in the Match page of the Esc menu open the editor. There you fly over the map, click where each bot may be, and say its weapon, where it
looks and where it comes out. Each round draws some of those places and ends when you clear them, die or run out of time. In a defense
drill the bots come to you instead: you draw the path of each one, and they keep coming, a few at once and always at the same pace,
until you leave.

Any of them can have the spike already planted: point at a bomb site and press G in the editor, and say in the menu how long until it
explodes. In an attack drill it is yours, and they come to defuse it; in a defense drill it is theirs, and only defusing it (hold 4) wins.

In the Match page of the Esc menu, **Headshot Only** makes the bots take damage only in the head, and **Heal on Kill** says whether a kill fills your
life and armor: by mode, a defense drill heals and an attack drill does not. Neither changes the deathmatch, which has its own rules.

Glass that you can see through does not hide you: the bots see you behind it. They only shoot if their bullets go through it. Glass too
dark to see through is a wall for both sides.

Some pieces of a map move or break, as in the game: on Ascent, the doors of A and B start open and F at their switch ("Use Object" in the
Controls page) closes and opens them, bullets turn them red and then destroy them, and the plates in mid and the glass of A break. Each round puts everything back.

You play as Jett in every mode but the rhythm one: smoke (C, hold to bend it), Updraft (Q), Tailwind (E, then E again to dash) and
Blade Storm (X, left button for one knife, right button for all of them), and holding the jump key glides. The keys are in the Controls
page. Smokes also hide you from the bots.

### Want to change something? Make a mod

You do not need a fork or a pull request to have the game your way. A mod is a folder with a small text file of code, which the game runs as
soon as you save it: weapons, damage, bullets, bots, movement, solid blocks, models, sounds, windows and whole training modes. Open MODS in the
menu and press CREATE, or read [the documentation](docs/MODS.md). To share one, send its folder. Pull requests are for what everyone should have.

### Planned

- **Horde, as a drill.** Enemies that come from every side, without end, used to be a mode of its own. It was removed because it is not
  worth a whole mode: it is planned to come back as a drill, next to the others.

## Build

You need Git, Visual Studio with C++ and the .NET 10 SDK, besides the `.env` of "Play".

```powershell
git clone -b private-rooms https://github.com/Shizub/ValEngine.git
cd ValEngine
powershell -ExecutionPolicy Bypass -File tools/dev.ps1 setup
powershell -ExecutionPolicy Bypass -File tools/dev.ps1 build
```

Then open `ValEngine.exe`, which the build leaves in the folder of the project. `dev.ps1 package` makes the same `.zip` of a release, in `build/package`.

## Structure

- `src/engine`: video, sound, collision and files
- `src/game`: player, weapons, bots, maps and modes
- `src/net`: 128 Hz UDP room transport, adaptive motion buffer, reliable channel, room codes and UPnP
- `src/app`: window, menus, private room integration and the main loop
- `tools/extractor`: reads the game files into `data/`
- `tools/mp_installer`: reversible Windows installer for MP-02
- `tests`: automatic tests

See [Architecture](docs/ARCHITECTURE.md) to change or add something, and [Testing](docs/TESTING.md) to check it. The game can stay
open meanwhile: what is played and what is worked on are separate copies.

Nothing read from the game goes into this repository: not the key, the mappings, or anything in `data/`. The only numbers of it here are
the table of the weapons that the tests use, `tests/weapon_stats.txt`. `tools/check_clean.ps1` looks for what must not be published, and GitHub
runs it on every change.

## Credits and Helping

- Upstream engine, renderer, drills, skins and rhythm mode: [koalabrezo/ValEngine](https://github.com/koalabrezo/ValEngine)
- Initial Private Rooms foundation (`feat/private-rooms`): [xFallinDevil/ValEngine](https://github.com/xFallinDevil/ValEngine)
- Protocol v2 (128 Hz sync, aim/animations/agents, Jett abilities, shared scoreboard, wall-vision toggle, UPnP fix and installer): this fork ([Shizub/ValEngine](https://github.com/Shizub/ValEngine))

Problems and ideas for this multiplayer fork go in [Issues](https://github.com/Shizub/ValEngine/issues), and changes in a pull request. Never send a key, a mappings file or anything extracted from the game, not even in an issue.

To translate the interface you do not need to know how to program, nor to build anything: [Translating](docs/TRANSLATING.md) shows how to do it in the
browser. Each language has a list of what is missing, and a language that is not there can be added.

## License

[GNU GPL 3.0](LICENSE). What it uses from others is in [THIRD_PARTY.md](THIRD_PARTY.md).
