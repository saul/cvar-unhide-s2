# cvar-unhide-s2

A Windows x64 plugin that reveals hidden and development-only console variables and commands in Counter-Strike 2.

**Verified on CS2 Steam build `26879581`** with server version `2000950` and engine changelist `11268870`. The plugin enables its commands on this build. The [command catalog](cvarlist.md) records the entries available in the verified session.

## Installation

1. Close CS2. Open **Manage → Browse local files** in Steam and back up `game/csgo/gameinfo.gi` and any existing `game/csgo/addons/bin/win64/server.dll`.
2. Download the Windows ZIP and SHA-256 file from GitHub Releases. Compare the listed hash with `Get-FileHash -Algorithm SHA256 .\cvar-unhide-s2-win64.zip`.
3. Copy `addons/bin/win64/server.dll` from the ZIP into `game/csgo/addons/bin/win64/server.dll`. Keep the original Valve DLL in `game/csgo/bin/win64/server.dll`.
4. Add `Game csgo/addons` immediately above `Game csgo` in the `FileSystem` → `SearchPaths` section of `game/csgo/gameinfo.gi`.
5. Start CS2 with `-insecure`. Add `-console` to open the console on startup. Steam can stay connected.

```diff
    SearchPaths
    {
+       Game    csgo/addons
        Game    csgo
        Game    csgo_imported
```

## Console commands

| Command | Effect |
| --- | --- |
| `cvarlist_md hidden` | Writes all entries, including hidden ones, to `game/csgo/cvarlist.md`. Run this first to record the original flags. |
| `cvar_unhide` | Reveals hidden, development-only and defensive entries for the current session. |
| `cvarlist_md` | Writes entries visible at the time of export. |

Use a local map for experimentation. For example, enter `sv_lan 1` and `map de_dust2`.

## Uninstall

Close CS2. Remove `Game csgo/addons` from `gameinfo.gi` or restore the backup for the same game build. Remove the addon DLL or restore the previous addon from backup. Remove `-insecure` when returning to the stock launch.

## Build

Install Visual Studio with MSVC v143 x64 and a Windows SDK. The repository pins the [AlliedModders S2SDK](https://github.com/alliedmodders/s2sdk/tree/64de8f6101e0697d935ff607b2da4e7dd3bc94c7) as a submodule.

```bat
git submodule sync
git submodule update --init
build.bat Release
```

Use `build.bat Debug` for a Debug DLL and PDB. Build outputs are in `build/Release/` or `build/Debug/`.

Original plugin by Saul Rennison, with SDK, enumeration and build contributions from vitalto. [MIT license](LICENSE.md)
