# Training modes

Nine modes on twelve maps: short fights, one after the other, each from its own start. Copy the `.drill` files into `drills/`, next to
`data/`, and start them from Play > Modes > Training.

| Name | Side | What it trains |
| --- | --- | --- |
| Angle Trainer | attack | clearing the angles people hold, one to three bots at a time, along a way marked on the floor |
| Duels | attack | the usual duels of the map against one bot, which holds or swings |
| Post-plant | attack | holding a site after the plant, against two or three bots that come back to it. There is no spike |
| Quickfire | attack | four to eight bots, each coming out as soon as the one before dies |
| Repeek | attack | the same place five times, with the bot somewhere else each time, then the next one |
| Retake | attack | going back into a site, along a way marked on the floor, against two to four bots |
| Blitz | defense | five bots that come out at a fixed pace, whether the one before died or not |
| Defender | defense | holding the opening and the middle of a round, against two to four bots |
| Waves | defense | three waves that run at the player from several ways and do not shoot: whoever gets there wins |

While one is played, Esc > Match > Fights chooses which of its fights come, or a single one, and changes to another mode of the
same map. Options says how they come.

The fights come from where players stood and walked in professional matches. They were made for [Open aim](https://github.com/unkwsr/open-aim),
an aim trainer under the MIT license in [LICENSE](LICENSE), and converted by `tools/openaim/convert.mjs`. The files only have coordinates, times
and names: nothing here is read from the files of the game. The format is explained in `src/game/drills/fight_plan.h`.

Names of the maps in the files: Bonsai is Split, Canyon Fracture, Duality Bind, Infinity Abyss, Jam Lotus, Juliett Sunset, Pitt Pearl, Plummet Summit, Port
Icebox, Rook Corrode and Triad Haven.
