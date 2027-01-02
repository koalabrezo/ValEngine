# Workshop

The WORKSHOP page of the menu shows what other people publish: drills and songs, with pictures and a description. The project hosts nothing and has no list of its own.
Everybody puts theirs wherever they want, and the player adds the links. A website can gather the ones of many people, and it is one more link.

## Publishing

1. In **WORKSHOP > PUBLISH**, tick one or several drills and songs, press **CONTINUE**, add pictures and press **PUT IN THE FOLDER**. Several at a time share the
   author, the description and the pictures, and each one can have its own later. It all goes to `my workshop`,
   beside the game.
2. Create a public repository of GitHub, with your usual account.
3. In it, make a release and put **every file** of the folder in it.
4. Your link is `github.com/name/repository`. Whoever adds it in **WORKSHOP > LINKS** sees what you publish.

When you are done, press **IT IS DONE** in PUBLISH: from then on the game knows what is online.

For a new version, PUBLISH says what changed since you published it. Tick it and press **UPDATE**: the name, the description and the pictures stay, and
**CHANGE ITS DETAILS** opens them as they are. Then **TO PUT ONLINE** lists the files that changed, and **OPEN THE FOLDER** has them selected. Edit your latest release,
delete from it the files with those names and drop the new ones. Another release works too, with **all** the files: only the latest one is read. Who is subscribed is told of it.
What the game remembers of this is in `local/published.json`, never in the folder.

Releases of GitHub are free, with up to 2 GB for each file and without a limit of downloads. Any other place with HTTPS works too. A video in H.264 at 720p is enough.
Publish only what you made or may share. Nothing read from VALORANT can go, so neither do the `.map` files: a drill is played on the map read from each one's game.

## Votes

A list may say the votes of each thing: BROWSE then puts first what is trending this week, and **VOTE** opens its page of GitHub, where a thumb up or down is the vote. The game
only reads the numbers, and never votes by itself. A list can say whatever it wants about its own things, so they are worth what the website that counts them is.

## Playing

- **SUBSCRIBE** downloads one thing. When its author publishes another version, the game says so and waits for **UPDATE**; **UPDATES BY ITSELF**, in SUBSCRIBED, is off
  until you choose it. Nothing else is downloaded, besides the lists and the pictures that are seen.
- A drill goes with yours. If you change it, its next version goes beside it. A song is in the rhythm mode, and EDIT A COPY makes one that is yours.
- The songs go in `workshop`, with 5 GB at most unless you say another limit. When there is no more room, the videos played the longest ago are deleted first, except the ones
  with **KEEP** and the one that plays. The song stays in the list and its video comes back with a click. What you made is never touched.
- **LINKS > Open the Links of Websites** lets the button of a website open the game. It only shows the thing, and asks before adding a new link.

## workshop.json

It is next to the files it names. `github.com/name/repository` means `https://github.com/name/repository/releases/latest/download/workshop.json`; another website, the
`workshop.json` in that address.

```json
{
  "valengine": 1,
  "name": "Maps of Loon",
  "items": [
    { "id": "night-drive", "kind": "song", "title": "Night drive", "author": "Loon", "about": "...",
      "cover": "night-drive.cover.jpg", "pictures": ["night-drive-1.jpg"],
      "file": { "url": "night-drive.beatmap", "size": 4210, "sha256": "..." },
      "video": { "url": "night-drive.mp4", "size": 31457280, "sha256": "..." } },
    { "id": "a-main", "kind": "drill", "title": "A main", "code": "VALDRILL1-..." }
  ],
  "sources": ["github.com/other/repository"]
}
```

- `id`: letters, numbers, `.`, `_` and `-`, up to 100. The same one is the same thing: with another `code` or `sha256`, it is a new version.
- Addresses are beside the list, or whole ones with HTTPS.
- `sources`: other lists, up to 50, shown with this one. The ones of those are not read.
- `vote`, `votes`, `against`, `week` and `updated`: the issue of GitHub where one votes, the votes for and against, the ones for it in seven days, and when it changed, in seconds.
  A website writes them; all of them may be missing.
- A `kind` that the game does not know is shown as needing a newer version.

## What the game does not trust

Only HTTPS, and only names of the internet: no numbers and no names of a local network, such as the router. A list or a picture that takes more than a minute is given up.
The lists that one recommends have 2000 things at most, all together. A list has 2 MB at most, a picture 1 MB, a beatmap 1 MB and a video 500 MB. A song is only kept if its size and SHA-256 are the ones of the list, and its video is an MP4.
Files get names made by the game, and a beatmap loses any path it had. Nothing that comes is ever run. Who has a link sees the address of who reads it, as any website,
and the page says so.

## A website

Any website that serves a `workshop.json` with whole addresses is a marketplace. Its button is a link like this, with both values escaped:

```
valengine://workshop?source=https%3A%2F%2Fexample.org%2Fworkshop.json&item=night-drive
```

## The code and its tests

- `src/workshop`: `source` reads the lists and the links, `library` has what is followed, its downloads and its room, `publish` makes the folder, `pictures` the pictures, and
  `shared` the rules of texts and beatmaps. What is followed is in `local/workshop.json`.
- `src/app/workshop`: the page, and what it needs of the application. `src/launcher` leaves the links of websites in `local/workshop.link`.
- `workshop_tests` has the rules, and with a server also the downloads:

  ```powershell
  python tests/fake_workshop.py 55481 build\served
  build\Release\workshop_tests.exe http://127.0.0.1:55481 build\served build\workshop_tests
  ```

- `tools/dev.ps1 workshop` opens the game with a workshop of this computer, and stops its server at the end: the folder of PUBLISH, or another one with `-Folder`. A game that is
  not installed also takes links of `http://127.0.0.1`.
