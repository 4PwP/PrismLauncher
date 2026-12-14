<p align="center">
  <img src="program_info/io.github.graphite_launcher.Graphite.svg" alt="Graphite logo" width="128">
</p>

<h1 align="center">Graphite</h1>

<p align="center">
  A Minecraft launcher with a liquid glass look.<br>
  Keep as many separate installations as you like, each with its own version, mods and settings.
</p>

<p align="center">
  <img src="docs/screenshots/main.png" alt="Main window in dark mode, with grouped instances on the left and the player's skin on the right" width="900">
</p>

> [!NOTE]
> Graphite is a fork of [Prism Launcher](https://prismlauncher.org). It is not made, endorsed by or affiliated with the Prism Launcher project, so please don't report problems with Graphite there.

## What's different

- **Glass interface** in dark and light mode, with six gem accents: sapphire, aquamarine, emerald, topaz, ruby and amethyst
- **Your player in 3D**, with your skin and cape, in the main window and on the accounts page
- **A layout you can rearrange** by dragging the parts of the main window around in the settings
- **Searchable settings** that find options by what is written next to them
- **Cancelling that works right away**, even when the connection drops during a download
- **Less disk space used**: old downloads are cleaned up, mods you already have are reused, and copied instances share their files on disks that support it (such as Btrfs)
- **An app picker** for choosing your text editor and other tools, instead of hunting for their path
- **Quick join**: start an instance straight into one of its saved servers from the right-click menu

Everything Prism Launcher is good at is still here: modpacks from Modrinth, CurseForge, ATLauncher, FTB and Technic, all the usual mod loaders, updates for your mods, and importing and exporting instances.

## Screenshots

### Light mode

<img src="docs/screenshots/light.png" alt="Main window in light mode" width="900">

### Mods

Install, update, and turn mods on or off for each instance.

<img src="docs/screenshots/mods.png" alt="List of installed mods with details about the selected one" width="900">

### Modpacks

Browse and install packs without leaving the launcher.

<img src="docs/screenshots/modrinth.png" alt="Browsing Modrinth modpacks" width="900">

### New instance

<img src="docs/screenshots/new-instance.png" alt="Choosing a Minecraft version and mod loader" width="900">

### Appearance and accounts

| Appearance | Accounts |
| --- | --- |
| <img src="docs/screenshots/appearance.png" alt="Appearance settings with colors and layout"> | <img src="docs/screenshots/accounts.png" alt="Accounts page with a 3D preview of the skin"> |

## Building

There are no ready-made downloads, so you build it yourself. These steps are for Fedora; other distributions have the same packages under similar names.

1. Install what's needed:

   ```sh
   sudo dnf install gcc-c++ cmake ninja-build extra-cmake-modules git-core pkgconf-pkg-config \
     qt6-qtbase-devel qt6-qtbase-private-devel qt6-qtnetworkauth-devel qt6-qtsvg qt6-qtimageformats \
     qt6-qttools-devel cmark-devel gamemode-devel libarchive-devel qrencode-devel tomlplusplus-devel \
     vulkan-headers zlib-ng-compat-devel java-25-openjdk-devel scdoc
   ```

2. Download the source code, together with the library it includes:

   ```sh
   git clone https://github.com/4PwP/PrismLauncher.git graphite
   cd graphite
   git submodule update --init libraries/libnbtplusplus
   ```

3. Build and install it into a folder of your choice:

   ```sh
   cmake -S . -B build/release -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$PWD/install"
   cmake --build build/release
   cmake --install build/release
   ```

4. Start it:

   ```sh
   ./install/bin/graphite
   ```

To run the tests, use `ctest --test-dir build/release`.

Graphite is developed and tested on Linux. The Windows and macOS code from Prism Launcher is still there, but hasn't been tried with these changes.

## Playing

You need a Microsoft account that owns Minecraft: Java Edition. Without one, you can only start the demo.

Your instances and settings are in `~/.local/share/Graphite`. Start it with `--dir <folder>` to keep them somewhere else.

## If you publish your own build

[CMakeLists.txt](CMakeLists.txt) still contains Prism Launcher's API keys. The Prism Launcher project asks forks to replace them with their own, or to set them to `""`, which turns off the features that need them. By building with them, you accept the [Microsoft Identity Platform Terms of Use](https://docs.microsoft.com/en-us/legal/microsoft-identity-platform/terms-of-use) and the [CurseForge 3rd Party API Terms and Conditions](https://support.curseforge.com/en/support/solutions/articles/9000207405-curse-forge-3rd-party-api-terms-and-conditions).

## Credits and license

Graphite builds on the work of the [Prism Launcher](https://github.com/PrismLauncher/PrismLauncher), PolyMC and [MultiMC](https://github.com/MultiMC/Launcher) contributors.

The code is available under the [GPL-3.0-only](LICENSE) license. See [COPYING.md](COPYING.md) for the licenses of everything that's included.

The logo is based on the Prism Launcher logo by the Prism Launcher Contributors, with a recolored outline, and is available under [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/).

Minecraft is a trademark of Mojang Synergies AB. Graphite is not an official Minecraft product, and is not approved by or associated with Mojang or Microsoft.
