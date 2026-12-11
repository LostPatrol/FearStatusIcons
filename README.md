<!-- Describe the fear status icon and its multiplayer installation. -->
![Fear Status Icons cover](docs/cover.png)

# Fear Status Icons

Shows a small fear hexagon alongside the other status icons on enemy health bars in Deep Rock Galactic. The host checks the native pawn flag and AI blackboard on enemies with pathfinder movement. The icon clears when the AI clears its flee flag.

## Install

Download the release ZIP and import it into MINT on the host and all clients. For solo play, install the same ZIP on your own game. The release targets Windows Steam Season 07 build `27284476`.

## Build

Run `pwsh -File scripts/Build-Pak.ps1 -BuildRoot <local-build-directory>` with Unreal Engine 4.27.2 and its Windows C++ toolchain. The result is a ZIP in `dist/`. The installed game supplies the original Fear upgrade texture and health bar.
