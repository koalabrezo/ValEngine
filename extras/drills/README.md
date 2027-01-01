# Drill pack

470 drills for the 13 maps. Copy the `.drill` files into `drills/`, next to `data/`: each map lists its own.

| Name | What it trains |
| --- | --- |
| Common places from ... | a few bots, where defenders are most often. Start with this one |
| Pre-aim from ... | clearing a site or mid: 12 to 15 bots a round, drawn from up to 60 places defenders held |
| Off angles from ... | places that get more kills than the time spent there would suggest |
| Rare corners from ... | the next places, less used |
| Region - ... | 3 to 5 bots in one part of the map |
| Retake 1v3, 1v4 | the spike is down and the bots are where attackers stayed after a plant |
| Aim - ... | microflicks, a target crossing, switching between targets, and stopping to shoot |

The places come from the positions of players in two sources, grouped so that each mark is a place that is used and not one player once:

- Official matches of 2023 and 2024 (VCT International, Game Changers and Challengers, from the data Riot publishes), 16 to 38 a map. Corrode and Summit are not in them.
- The minimap of broadcasts of 2026, one to three matches a map, read every 5 seconds or so and only before the plant. It does not say the height, which comes from the
  floor of the map. Corrode and Summit have only this, so their places are less certain.

They are only coordinates: nothing here is read from the files of the game.

Files are named after the map in the game: Bonsai is Split, Canyon Fracture, Duality Bind, Foxtrot Breeze, Infinity Abyss, Jam Lotus,
Juliett Sunset, Pitt Pearl, Plummet Summit, Port Icebox, Rook Corrode and Triad Haven.

Two lines are newer than some versions of ValEngine, which ignore them. `still 1` keeps the bots at their marks; without it they move as usual. `often N`, after a place,
makes it have a bot more or less often; without it all places are alike.
