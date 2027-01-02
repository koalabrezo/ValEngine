# Servers

The server decides the whole match: where each one is, what each bullet hits and who wins. It has no video or sound, and nothing of VALORANT: the
maps come from the computer of whoever runs it, and are not to be given to anybody else.

## The maps

In a computer with the game, with the maps you want already added in the main menu:

```
ValEngine.exe --server-data <folder>
```

It writes a `.stage` for each map and `WeaponStats.txt`. Copy that folder to where the server runs. After an update of VALORANT that changes a
map, do it again: only who has the same version of the map can join.

## Running it

With Docker, in the `server` folder, with the maps in `server/data`:

```
docker compose up -d --build
```

Without it, in Linux or Windows:

```
cmake -S server -B build/server -DCMAKE_BUILD_TYPE=Release
cmake --build build/server --config Release
```

and then run `valengine-server` with `DATA_DIR` pointing to the maps. `--check` reads every map and says what is in it.

The port is UDP 27015: open it in the firewall and, at home, in the router.

## Settings

They come from the environment, or from a `server.env` in the same folder, with one `NAME=value` in each line. `server/compose.yml` explains each one.

| Setting | |
|---|---|
| `SERVER_NAME`, `PASSWORD`, `PORT` | what the list shows, what is asked to join, and the UDP port |
| `MODE`, `MODES` | `deathmatch`, `headshots`, `snipers`, `pistols` or `retake`; and the ones people may vote for |
| `MAPS` | only these, separated by commas; empty: all there are |
| `MAX_PLAYERS`, `SPECTATORS`, `SPECTATOR_DELAY` | places to play and to watch, and how many seconds late they watch |
| `BOTS`, `BOTS_RANK`, `KILLS_TO_WIN` | whether bots fill the places, how well they play and the goal |
| `LANGUAGE` | of what the server says in the chat: `en` or `pt` |
| `DATA_DIR`, `DRILLS_DIR` | where the maps and the drills are |

## Retake

It needs to know where people stand in each bomb site, and takes that from drills: `.drill` files in `DRILLS_DIR`, made in the editor. For each
site, one defense drill with the spike already planted, and its places; the starts of the attack drills of that map are more ways into the site.
This project has no such drills, so a retake needs yours. The other modes need none.
