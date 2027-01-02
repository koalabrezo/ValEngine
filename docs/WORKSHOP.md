# Workshop

The WORKSHOP page of the menu has the drills that people share. There is one list for everybody, in the repository
[ValEngine-Workshop](https://github.com/koalabrezo/ValEngine-Workshop), which only has that. The game reads it when the page opens, and never before.

## Sharing a drill

1. In **WORKSHOP > PUBLISH**, press **PUBLISH** beside one of your drills.
2. Your browser opens a page of GitHub that is already filled in. Write a description if you want, and press **Create**. It needs an account, which is free.
3. In a few minutes it is in **BROWSE**, for everybody.

To share a new version, publish it again with the same name: it takes the place of the one before, with its votes. To take it out, close its page.
A drill whose code does not fit in a link has it copied, to be pasted in that page.

## Its picture

Nobody sends a picture: the game makes both from the code of the drill.

- **The photo** is the map in the game, seen from where the player starts. `ValEngine.exe --photos` takes the ones on the screen and the next ones of the list, a map at a time, in a process of its own, unseen and behind
  everything else, and keeps them in `local/photos`, 300 at most. Without the map, it is the picture of the map.
- **The minimap** is the part of it where the drill happens, with an arrow where the player starts, a red point at each place where a bot may be, lines for where they go, and the spike.
  The minimaps are read from your own game.

## Playing

- **SUBSCRIBE** puts a drill with yours. **PLAY** opens it, in the map read from your own game.
- When its author publishes another version, the game says so and waits for **UPDATE**. **UPDATES BY ITSELF**, in SUBSCRIBED, is off until you choose it.
- In the maps and in the Esc menu, a drill that you subscribed to says **WORKSHOP** and its author. If you change it, it says **WORKSHOP, EDITED**, and its next version goes beside it.
- **VOTE** opens its page of GitHub, where a thumb up or down is the vote. BROWSE shows first what is trending this week. The game only reads the numbers.

## How the list is made

Each drill is an issue of that repository. When one is opened, changed or closed, a workflow there reads all of them, checks their codes, and writes `workshop.json` in its branch
`list`. What is not a drill gets a comment that says why, and is left out. Votes are counted every hour.

```json
{
  "valengine": 1,
  "name": "ValEngine Workshop",
  "items": [
    { "id": "d12", "kind": "drill", "title": "A main", "author": "loon", "about": "...", "code": "VALDRILL1-...",
      "vote": "https://github.com/koalabrezo/ValEngine-Workshop/issues/12", "votes": 9, "against": 1, "week": 3, "updated": 1798800000 }
  ]
}
```

- `id`: the same one is the same drill: with another `code`, it is a new version.
- `vote`, `votes`, `against`, `week` and `updated`: its page, the votes for and against, the ones for it in seven days, and when it changed, in seconds.
- The map, the side and the places come from the code, and not from what the list says. A `kind` that the game does not know is left out.

## What the game does not trust

The list is text and nothing else: no file, picture, song or video comes with it, and nothing in it is ever run. The game checks every code again, with the rules of the codes that
people send to each other. The only address it asks is the one of the list, in GitHub, so who shares a drill is not told who sees it. It has 2 MB and 2000 drills at most, and is given
up after a minute. The only pages it opens are the ones of that repository.

## The code and its tests

- `src/workshop`: `source` reads the list and makes the link of PUBLISH, and `library` has what was chosen, which is in `local/workshop.json`.
- `src/app/workshop`: the page, `drill_photos` and `drill_picture`, and what it needs of the application.
- `workshop_tests` has the rules, and with a server also what the library does with a list:

  ```powershell
  python -m http.server 55481 --bind 127.0.0.1 --directory build\served
  build\Release\workshop_tests.exe http://127.0.0.1:55481 build\served build\workshop_tests
  ```

- `VAL_WORKSHOP` opens the game with a list of this computer, in a [test](TESTING.md).
