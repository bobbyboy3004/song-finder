# Song Finder

A Geometry Dash 2.2091 mod for Geode 6.1.0 that finds every level using a song.

## Install

In the game, open Geode, use the button to add a mod from a file, pick `bobbyboy.song-finder.geode`, then restart.

## Get the Windows, Mac or iPhone version

1. Make a new repository on GitHub and upload everything in this folder, including the hidden `.github` folder.
2. Open the **Actions** tab and wait for **Build Geode Mod** to finish.
3. Download **Build Output** and unzip it. The `.geode` file inside works on every platform.

To build on your own computer instead, install the Geode CLI and SDK, then run `geode build`.

## Files

- `src/hooks.cpp`: the buttons added to the game
- `src/SongPicker.cpp`: the song search popup
- `src/Songs.cpp`: recent songs, song lookup and building the level search
- `mod.json`: name, version and settings
