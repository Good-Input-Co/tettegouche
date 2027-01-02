<p align="center">
  <img src="assets/readme/banner.webp" alt="Tettegouche. Search open on a dark desktop, showing every app." width="100%">
</p>

Tettegouche is a launcher for KDE Plasma. Press `Meta` to find apps, files and
settings, do a sum, or browse your folders. Small islands in the panel show what's
going on, such as the song playing or a file downloading. What you type stays on
this computer unless you search the web.

<p>
  <a href="#install"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/pill-install-dark.png"><img src="assets/readme/pill-install-light.png" alt="Install" width="88"></picture></a>
  <a href="docs/INPUT.md"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/pill-controls-dark.png"><img src="assets/readme/pill-controls-light.png" alt="Controls" width="106"></picture></a>
  <a href="docs/README.md"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/pill-docs-dark.png"><img src="assets/readme/pill-docs-light.png" alt="Docs" width="80"></picture></a>
  <a href="https://shuffleplasma.com"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/pill-shuffle-dark.png"><img src="assets/readme/pill-shuffle-light.png" alt="Shuffle for Plasma" width="189"></picture></a>
</p>

Free and open source, for KDE Plasma 6.7 or newer on Wayland. It takes the place
of Plasma's Application Launcher. You don't need a touchscreen.

## Search

Start typing, and apps, files and settings show as you go. Search also works out
sums and conversions, and tells you the time in another city. Before you type, it
shows what you used lately.

<img src="assets/readme/features/search.webp" alt="Search with cabin typed in. It found a folder, a spreadsheet and a packing list, with actions under the folder." width="100%">

| To | Touch or mouse | Keys |
| --- | --- | --- |
| Open or close Search | Tap or click the dot in the panel | `Meta` |
| Open a result | Tap or click it | `Up` and `Down`, then `Enter` |
| Do more with an app or file | Hold or point at it, then choose one of the actions under it | `Right`, then `Down` |
| Search the web | Tap or click **Search the web for…** | `Enter`, when nothing here has that name |

You can also type what you want done:

- **"bluetooth off"** or **"do not disturb until 3"** changes the setting.
- **"keep awake 1h"** keeps the computer awake for an hour. It needs
  [Temperance](https://github.com/Good-Input-Co/temperance), the status bar.
- **"remind me to call the bank at 3"** or **"note: milk"** opens a note with your
  words in it. It needs [Gooseberry](https://github.com/Good-Input-Co/gooseberry),
  the notes app.

## Apps

Apps shows everything you have installed: A to Z, most used or newest.

<img src="assets/readme/features/apps.webp" alt="Apps, showing every installed app from A to Z, with two of them in a Graphics folder." width="100%">

| To | Touch or mouse | Keys |
| --- | --- | --- |
| Open Apps | Tap or click **Apps** in Search | `Meta+G` |
| Make a folder | Drag one app onto another. With a finger, hold it first | |
| Hide, rename or uninstall an app | Hold it, or right-click it | |
| Make the icons larger or smaller | Pinch | `Ctrl` with `+` or `-` |

## Files

Files browses your folders, drives and Android phones, with tabs and a Trash. A
copy keeps going if you close the window.

<img src="assets/readme/features/files.webp" alt="Files, showing a folder of photos, with Home, Downloads and Trash at the left." width="100%">

| To | Touch or mouse | Keys |
| --- | --- | --- |
| Open Files | Tap or click **Files** in Search | `Meta+E` |
| Open a file | Tap or double-click it | Arrow keys, then `Enter` |
| Open a new tab | Tap or click **New tab** in the folder's menu | `Ctrl+T` |
| Go back | Tap or click **Back** | `Alt+Left` |
| Give Files a window of its own | Tap or click **Pop out** | |

If Dolphin, Plasma's file manager, is installed, it has `Meta+E` already. Take the
key from it in System Settings, under Shortcuts, and give it to Tettegouche.

## Islands

Islands sit beside the dot in your panel, and come and go with what is happening:

- music and video
- files being copied, moved or downloaded
- a drive or memory card you just plugged in
- a screen being shared or recorded, with a **Stop** button
- an app waiting for your answer

<img src="assets/readme/features/islands.webp" alt="The dock with the card of the music island open above it: a cover, the song, and the play buttons." width="100%">

| To | Touch or mouse |
| --- | --- |
| Open an island's card | Tap or click it |
| Set an island aside | Flick it sideways |
| Open Apps or Files in its own window | Press the dot, slide onto the name, and let go |

## More in Search

These join the row along the top of Search:

- **Notes,** if [Gooseberry](https://github.com/Good-Input-Co/gooseberry) is
  installed.
- **Helpers,** if [Split Rock](https://github.com/Good-Input-Co/split-rock) is
  installed. They update the computer, free up space and more. The name changes to
  **Ask** once Split Rock's Ask is installed too.
- **People,** your phone's contacts from KDE Connect, once you turn it on in the
  widget's settings.

[docs/INPUT.md](docs/INPUT.md) has every gesture and key.

The pictures show Tettegouche on the full Shuffle desktop, where the dot is in the
dock. On its own, the dot goes on your Plasma panel.

## Before you install

- **Install it again after each Plasma update.** Until you do, the islands for
  waiting apps and for Plasma's file transfers don't show.
- **Search finds the files that KDE has indexed,** as Dolphin does. If KDE's file
  search is off, Search finds no files.
- **Search stays ready after you close it,** hidden, so it opens faster next time. It
  adds no background service to do that.
- **We test on Arch Linux and CachyOS.**

[Known limits](docs/LIMITATIONS.md) has the rest.

## Install

These steps are for Arch Linux and CachyOS. Tettegouche is built on your computer
from the code on this page. Type the commands into Konsole, Plasma's terminal.

1. Check your Plasma version. It must say 6.7 or higher.

   ```bash
   plasmashell --version
   ```

2. Update your computer, install what the build needs, and download Tettegouche.
   Type your password when asked, and answer `Y`.

   ```bash
   sudo pacman -Syu --needed base-devel git cmake ninja extra-cmake-modules python ripgrep gettext qt6-base qt6-declarative qt6-svg qt6-tools kbookmarks kcoreaddons kfilemetadata kglobalaccel ki18n kio krunner kservice bluez-qt solid kirigami kpackage layer-shell-qt libplasma plasma-workspace plasma-activities-stats kactivitymanagerd appstream-qt kate okular ffmpegthumbs kdegraphics-thumbnailers kdeplasma-addons
   cd ~ && git clone https://github.com/Good-Input-Co/tettegouche.git
   ```

   If that updated Plasma or the kernel, restart the computer now.

3. Install it. It asks for your password after the tests. The panel goes away for
   a moment, and your windows stay open. It ends with **Tettegouche installed**.

   ```bash
   cd ~/tettegouche && ./install.sh
   ```

4. Right-click the panel and choose **Add Widgets…**. Drag **Tettegouche** to the
   panel's left end, then remove Plasma's **Application Launcher**. Now `Meta`
   opens Search.

<details>
<summary>Update or remove it</summary>

To get a newer Tettegouche, and after each Plasma update:

```bash
cd ~/tettegouche && git pull && ./install.sh
```

To remove it, run this. It puts Plasma's Application Launcher back where the dot
was.

```bash
cd ~/tettegouche && ./uninstall.sh
```

</details>

<details>
<summary>If the install stops</summary>

The installer changes nothing on the system until every test has passed. Fix the
cause and run `./install.sh` again.

- **A package is missing:** run step 2's `pacman` line again.
- **It stops at `words-test`:** the tests need the English (US) language files,
  which some systems don't have. Add them, then run the installer again:

  ```bash
  sudo sed -i 's/^#en_US.UTF-8 UTF-8/en_US.UTF-8 UTF-8/' /etc/locale.gen
  sudo locale-gen
  ```

- **It says the panel still holds the previous widget:** sign out and back in.

</details>

## For developers

<details>
<summary>Working in this repository</summary>

Start with [AGENTS.md](AGENTS.md), the rules for working here, and
[docs/ARCHITECTURE.md](docs/ARCHITECTURE.md), how the parts fit together.
[docs/README.md](docs/README.md) lists every other page. Run `tests/verify.sh`
before you propose a change. It checks the text, builds the code and runs the
tests. GitHub runs the same checks on pull requests that change the code, with
the Qt and KDE packages Arch Linux ships at the time.

| Folder | What is in it |
| --- | --- |
| `src/` | The launcher: search, file operations, and where the islands get their information |
| `qml/` | What Search, Apps, Files, Notes and People look like |
| `applet/` | The panel widget: the dot, the islands and the settings page |
| `people/` | A Python library that reads contacts, for the People mode |
| `data/` | Launcher entries, icons, and the services that let Files act as the file manager or file chooser |
| `assets/` | Icons drawn in the app, and this page's pictures |
| `topbar/` | The bar along the top of a window, shared with other Good Input apps |
| `po/` | The translations |
| `tools/` | The check that every on-screen word can be translated |
| `tests/` | The automated checks |
| `docs/` | How each part behaves |

</details>

## Part of Shuffle

Tettegouche works on its own. In [Shuffle for Plasma](https://shuffleplasma.com), a
desktop for any PC, especially tablets, it is called Search and is already set up
with these:

<p align="center">
<a href="https://github.com/Good-Input-Co/kadunce"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/dock-kadunce-dark.png"><img src="assets/readme/dock-kadunce-light.png" alt="Kadunce" width="112"></picture></a> <a href="https://github.com/Good-Input-Co/tettegouche"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/dock-tettegouche-dark.png"><img src="assets/readme/dock-tettegouche-light.png" alt="Tettegouche" width="112"></picture></a> <a href="https://github.com/Good-Input-Co/temperance"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/dock-temperance-dark.png"><img src="assets/readme/dock-temperance-light.png" alt="Temperance" width="112"></picture></a> <a href="https://github.com/Good-Input-Co/gooseberry"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/dock-gooseberry-dark.png"><img src="assets/readme/dock-gooseberry-light.png" alt="Gooseberry" width="112"></picture></a> <a href="https://github.com/Good-Input-Co/split-rock"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/dock-split-rock-dark.png"><img src="assets/readme/dock-split-rock-light.png" alt="Split Rock" width="112"></picture></a> <a href="https://github.com/Good-Input-Co/shuffle-keyboard"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/dock-shuffle-keyboard-dark.png"><img src="assets/readme/dock-shuffle-keyboard-light.png" alt="Shuffle Keyboard" width="112"></picture></a> <a href="https://github.com/Good-Input-Co/output-browser"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/dock-output-dark.png"><img src="assets/readme/dock-output-light.png" alt="Output Browser" width="112"></picture></a>
</p>

## Help and bugs

Report a bug in this repository's [Issues](../../issues). Say what you did, what
happened, your Plasma version (`plasmashell --version`) and your Tettegouche
version (`git describe --tags` in its folder).

## License

Tettegouche is licensed under GPL-2.0-or-later. See [LICENSE](LICENSE).

The project names and marks are not covered by that license. See
[docs/TRADEMARKS.md](docs/TRADEMARKS.md).

## Photo credits

The photos in the pictures are from [Unsplash](https://unsplash.com). The album cover is by
[Spencer Bergen](https://unsplash.com/photos/jC1HwWiys5g).

<p align="center"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/good-input-white.png"><img src="assets/readme/good-input-ink.png" alt="Good Input" width="140"></picture><br><i>Good software starts with good input.</i></p>
