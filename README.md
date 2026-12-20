![Fear Status Icons cover](docs/cover.png)

# Fear Status Icons

Adds a purple fear icon to enemy health bars in Deep Rock Galactic. The icon follows the enemy's flee state, regardless of which weapon or perk caused it. A hit with a chance to cause fear only shows the icon when fear takes effect.

## Install

Import the release ZIP into MINT. For co-op, install the same version on the host and all clients. The host checks the enemy AI and sends the icon to the team. Installing only on a client leaves it without that signal.

In a solo mission, try a Praetorian with the Coil Gun's Fear Trajectory or the Thunderhead's Suppressive Fire upgrade. Keep the fleeing enemy in your sights. The icon appears on the game's target health bar and disappears with it. A very brief escape can end before the next check or network update.

## Build

Run `pwsh -File scripts/Build-Pak.ps1 -BuildRoot <local-build-directory>` with Unreal Engine 4.27.2 and its Windows C++ toolchain. The result is a ZIP in `dist/`. The installed game supplies the original Fear upgrade texture and health bar.
