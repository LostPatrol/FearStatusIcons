<!-- Describe the fear status icon and its multiplayer installation. -->
# Fear Status Icons

Shows a small fear hexagon alongside the other status icons on enemy health bars in Deep Rock Galactic. The host uses the game's actual fear state, so resisted effects and stun-only outcomes do not activate the icon. The icon clears when the enemy recovers.

## Install

Download the release ZIP and import it into MINT on the host and all clients. For solo play, install the same ZIP on your own game. The release targets Windows Steam Season 07 build `27284476`.

## Build

Run `pwsh -File scripts/Build-Pak.ps1 -BuildRoot <local-build-directory>` with Unreal Engine 4.27.2 and its Windows C++ toolchain. The result is a ZIP in `dist/`. The installed game supplies the original Fear upgrade texture and health bar.
