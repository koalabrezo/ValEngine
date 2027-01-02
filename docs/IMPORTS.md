# Import performance

The extractor keeps the existing file formats, quality settings and per-file versions. Built packages include ReadyToRun images for Windows x64. Use the normal setup and package steps from the project README. Setup applies both CUE4Parse patches in order. The second patch makes package import slots lazy and exposes two lookups for the audio fallback.

## How the reader works

- Opening Collection starts a private reader when memory permits. It prepares material tables, audio directories and equipment names. An immediate request can run during preparation. No completed skin needs to be present.
- The app sends one catalog selection at a time over an anonymous pipe. The reader writes under the chosen data folder. Its startup log is `skin-session.log` and the latest conversion log is `read.log`. A broken pipe falls back to the single-skin command. A reported conversion error is surfaced to the player.
- Closing the app or leaving Collection for about 30 seconds releases an idle reader. Other imports run at lower priority during an equip request.
- A provider keeps package windows per thread and decoding mode, shared shader and sound directories, and bounded caches for shader groups, detailed sound banks and decoded audio. The next process opens the current installation again.
- Map conversion overlaps ambience and texture reads with scenery. Parallel jobs retain ordering on disk. The banner reader keeps the original frame rate, reuses shared panels, and resolves name collisions in catalog order. Existing cached textures stay in place during ordinary imports.

## Repeating a skin comparison

Choose a scratch directory with enough free space for two copies of the chosen skin per round. Both readers should use the same installation and mappings through their usual local configuration. The script reads the weapon catalog under `-ProfileFolder` and defaults to its installed reader. Use `-OriginalReader` to specify a different baseline executable. The script writes to a unique test directory below the scratch path. The default is the pink variant of the Popmonz Sheriff. Use `-Weapon` and `-Skin` to select another exact catalog entry.

```powershell
.\tools\benchmark_imports.ps1 -ProfileFolder $originalFolder -NewReader $newExtractorExe -ScratchFolder $scratch -Rounds 3
```

Each pair alternates the executable that goes first. Timing covers process start through exit. Hashing runs separately and includes every grip, form and version file. A mismatch stops the script and keeps the test outputs for inspection. Keep these files local. The script records successful results in `times.csv`.

The in-app worker also accepts `skin-session <data folder>`. With no request in the pipe, it replies with the single byte `R` when ready. Each UTF-8 input line contains the catalog chroma, a tab, and the level. The reader replies with `B` when the request begins, then `1` for success or `2` for failure. An early request can receive `B` before any readiness byte. Close stdin to end a session. Measure worker startup and request time separately.

For a full first-run check, use the built-in hidden test mode with `VAL_SETUP=1`, a new test folder and a separate empty data folder containing no cached imports. Compare the same menu load on both builds. See [Testing](TESTING.md). The native `reader` test uses a small stand-in process to cover reuse, failure, fallback, cancellation and idle teardown without requiring any installed assets.
