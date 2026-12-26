<p align="center">
  <img src="assets/readme/hero-1226.jpg" alt="Search open over the desktop: &quot;shore&quot; finds a presentation, a folder, photos, a document and a note" width="100%">
</p>

<h1><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/name-dark.png"><img src="assets/readme/name-light.png" alt="Tettegouche" width="416"></picture></h1>

A launcher for KDE Plasma. Press `Meta`, or tap the dot in your panel, to find
applications, files and settings, do a quick sum, or browse your folders. Small
islands beside the dot show what's going on now, such as the song playing or a
file downloading. What you type stays on this computer unless you search the web.

<p>
  <a href="#install"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/pill-install-dark.png"><img src="assets/readme/pill-install-light.png" alt="Install" width="88"></picture></a>
  <a href="#controls"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/pill-controls-dark.png"><img src="assets/readme/pill-controls-light.png" alt="Controls" width="106"></picture></a>
  <a href="docs/README.md"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/pill-docs-dark.png"><img src="assets/readme/pill-docs-light.png" alt="Docs" width="80"></picture></a>
  <a href="https://shuffleplasma.com"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/pill-shuffle-dark.png"><img src="assets/readme/pill-shuffle-light.png" alt="Shuffle for Plasma" width="189"></picture></a>
</p>

Free and open source, for KDE Plasma 6.7 or newer on Wayland. Tested on every
Plasma release since 6.7. It takes the place of Plasma's Application Launcher.
Works on its own; part of Shuffle for Plasma.

## What you get

<table>
  <tr>
    <td width="50%" valign="top"><img src="assets/readme/features/search-1226.jpg" alt="Search turning &quot;18 C in F&quot; into 64.4 degrees Fahrenheit"><br><b>Private search</b><br>Find applications, files and settings as you type, or work out a sum or a conversion. Your words go online only when you search the web.</td>
    <td width="50%" valign="top"><img src="assets/readme/features/apps-dec.jpg" alt="Apps in Search, every application with its icon, from A"><br><b>Apps</b><br>See everything installed: A to Z, most used or newest. Drag one application onto another to make a folder.</td>
  </tr>
  <tr>
    <td width="50%" valign="top"><img src="assets/readme/features/files-1215.jpg" alt="Files showing a folder of trip photos"><br><b>Files</b><br>Browse folders, drives and phones, with tabs. A copy keeps going if you close the window.</td>
    <td width="50%" valign="top"><img src="assets/readme/features/live-dec.jpg" alt="A card above the dock saying one file is being downloaded"><br><b>Live activity</b><br>See the song playing, downloads, copies and a shared screen in your panel. Tap one to open its card, as here.</td>
  </tr>
  <tr>
    <td width="50%" valign="top"><b>Any input</b><br>Use touch, a mouse or a keyboard. It follows your light or dark color scheme.</td>
    <td width="50%" valign="top"><b>Works on its own</b><br>All you need is Plasma. More modes join Search if you also install Gooseberry, for notes, or Split Rock, which looks after the computer.</td>
  </tr>
</table>

The pictures show Notes and Ask along the top of Search because Gooseberry and
Split Rock are installed there too.

## Controls

<table>
  <tr><th>Task</th><th>Touch</th><th>Keyboard</th></tr>
  <tr><td><b>Search</b></td><td>Tap the dot</td><td><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/key-meta-dark.png"><img src="assets/readme/key-meta-light.png" alt="Meta" width="40" height="22"></picture></td></tr>
  <tr><td><b>Apps</b></td><td>Tap Apps in Search</td><td><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/key-meta-g-dark.png"><img src="assets/readme/key-meta-g-light.png" alt="Meta+G" width="54" height="22"></picture></td></tr>
  <tr><td><b>Files</b></td><td>Tap Files in Search</td><td><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/key-meta-e-dark.png"><img src="assets/readme/key-meta-e-light.png" alt="Meta+E" width="53" height="22"></picture></td></tr>
  <tr><td><b>Ambient</b></td><td>Tap the island</td><td>—</td></tr>
</table>

**Ambient** is the name for the islands beside the dot. If Gooseberry is
installed, `Meta+N` starts a quick note.

Every tap, click and key is in [docs/INPUT.md](docs/INPUT.md).

<details>
<summary>Changing the keys</summary>

- **`Meta`** needs no setup. Plasma gives it to the first launcher on the panel,
  and Tettegouche is one, as Plasma's Application Launcher is.
- **`Meta+G`, `Meta+E` and `Meta+N`** are in System Settings, under Shortcuts.
  Look for Tettegouche, or for Search if you use Shuffle.
- **Dolphin**, Plasma's file manager, already uses `Meta+E` if it's installed.
  Take the key away from Dolphin on the same page to open Files with it.

</details>

## Search

Tap the dot or press `Meta`. Before you type, Search shows the applications and
files you used lately, leaving out applications that are already open or pinned
in the dock. A row along the top switches to:

- **Apps** and **Files**, always
- **Notes**, if Gooseberry is installed
- **People**, your phone's contacts from KDE Connect, once you turn it on in the
  widget's settings
- **Helpers**, if Split Rock is installed; it's called **Ask** once Split Rock's
  Ask is installed too

To open one of these in its own window, press the dot, slide onto its name and
let go.

Files come from Baloo, the file index KDE already keeps for Dolphin. After you
close Search it stays ready, hidden, so it opens faster next time. Tettegouche
adds no background service to do that.

**Search the web** opens your browser with your words in DuckDuckGo. Pressing
`Enter` does the same when nothing on this computer is named for what you typed.

<details>
<summary>What Search finds</summary>

- Installed applications
- KDE's settings pages
- Files and recent documents. Files named for what you type come first, then
  documents with the words inside.
- Notes, while Gooseberry is running
- The answer to a sum, a unit conversion, or the time somewhere else, such as
  "time in London"
- Cards from Split Rock, such as "update" or "storage"
- Window layouts you saved with Split Rock

Your favorite sites and shelves from Output Browser show on Search's first
screen, if you use that browser.

What you opened before doesn't change the order of results. To uninstall an
application, touch and hold it or right-click it.

</details>

<details>
<summary>Quick actions: things you can type</summary>

| Type | What happens |
| --- | --- |
| "do not disturb until 3" | Turns on Do Not Disturb until 3 |
| "bluetooth off" | Turns Bluetooth off |
| "keep awake 1h" | Keeps the computer awake for an hour. Needs Temperance, the status bar |
| "remind me to call the bank at 3" | Opens a note with the reminder set. Needs Gooseberry |
| "note: milk" | Opens a new note with that text. Needs Gooseberry |
| "quick actions" | Lists all of these, each with a button to try it |

</details>

<details>
<summary>Apps</summary>

Apps shows every installed application. The **Actions** button in the search
field sets the order (A to Z, Most used or Newest installed), changes the size of
the icons and shows hidden applications.

- Drag one application onto another to make a folder. Tap the folder to open it
  in place.
- Touch and hold an application, or right-click it, to hide it, put it in a
  folder, change its name or icon, see where it came from, or uninstall it.
- Apps has its own icon in Plasma's menus, so you can pin it to a dock.

</details>

<details>
<summary>Files</summary>

Files is a file browser with tabs, the same places as Dolphin, a trash and
thumbnails. **Pop out** opens it in its own window. You can:

- Open, copy, move, rename, compress and delete files, and make folders
- Drag files between folders, and to or from other applications
- Open drives and Android phones, and eject drives
- Restore files from Trash, or delete them for good

A copy carries on if you close Search or the panel restarts. Network folders open
in Dolphin.

</details>

## Live activity

The islands beside the dot come and go with what is happening:

- Music and video
- Files being copied, moved or downloaded, and new files in Downloads
- A drive or memory card you just plugged in
- A screen being shared or recorded, with a **Stop** button
- An application waiting for your answer

Some are there whenever they can be used: a **+** for a quick note (needs
Gooseberry), your saved **Layouts** (needs Split Rock) and **Show desktop**. Split
Rock also shows an island when something needs attention, such as a disk filling
up.

<details>
<summary>How the islands behave</summary>

- Tap an island to open it as a card with more controls. An island with one job,
  such as a new drive, does that job instead.
- Flick an island sideways to set it aside.
- When the panel is crowded, islands drop names before buttons. Whatever doesn't
  fit goes behind a small numbered bubble.
- When something ends or its application closes, its island leaves. It never says
  a file finished unless the source says so.
- To turn the islands off, clear **Show islands beside the launcher** in the
  widget's settings. Right-click the dot to get there.

</details>

<details>
<summary>Details under a setting</summary>

When a settings page turns up in Search, some show a little of their current
state underneath: connected Bluetooth devices, sound outputs, networks, displays,
the battery, printers, drives, paired phones, default applications and Night
Light. Choosing one opens the settings page, where you make any change.

</details>

<details>
<summary>On its own, or with Kadunce and Shuffle</summary>

Tettegouche works on its own. Choosing an application that's already open brings
its window forward. With Kadunce, that also works for a window inside a card. If a
terminal, a browser or another application that offers New window is open only on
another of Kadunce's workspaces, a new window opens on this one. Expanded Apps and
Files can also use the space Kadunce provides.

Without Kadunce, which shows windows as cards, or with a version it can't use,
Tettegouche opens in its own window. **Pin to dock** and the room Search leaves
for Shuffle's bars need Shuffle.

</details>

## Install

**Quick start** for Arch Linux or CachyOS with Plasma 6.7 or newer. Paste this
into Konsole, Plasma's terminal:

```bash
sudo pacman -Syu --needed base-devel git cmake ninja extra-cmake-modules python ripgrep gettext qt6-base qt6-declarative qt6-svg qt6-tools kbookmarks kcoreaddons kfilemetadata kglobalaccel ki18n kio krunner kservice bluez-qt solid kirigami kpackage layer-shell-qt libplasma plasma-workspace plasma-activities-stats kactivitymanagerd appstream-qt kate okular ffmpegthumbs kdegraphics-thumbnailers kdeplasma-addons
git clone https://github.com/Good-Input-Co/tettegouche.git
cd tettegouche && ./install.sh
```

It asks for your password, builds Tettegouche, runs its tests and installs it. If
the first line updated Plasma or the kernel, restart the computer. Then put
Tettegouche on the panel: right-click the panel, choose **Add Widgets…**, search
for **Tettegouche** and drag it to the left end. Remove Plasma's own Application
Launcher so that `Meta` opens Search.

To undo all of it, run `./uninstall.sh`. It puts Plasma's Application Launcher
back.

We've only tested the install on Arch Linux and CachyOS. On another distribution
you'd have to find the matching packages yourself; there's no ready-made package
here. The build needs Qt 6.12 and KDE Frameworks 6.26 or newer.

<details>
<summary>Step by step</summary>

Tettegouche is built on your computer from the code on this page, so you type a
few commands into **Konsole**, Plasma's terminal. Open it from the application
launcher.

### 1. What you need

Check your Plasma version. It must say 6.7 or higher:

```bash
plasmashell --version
```

You also need to be in a Wayland session, the default on both Arch Linux and
CachyOS.

Bring the computer up to date. If you just did this for another Good Input app,
skip it:

```bash
sudo pacman -Syu
```

Restart if that updated `kwin`, `plasma-workspace` or the kernel (`linux`, or
`linux-cachyos` on CachyOS). Tettegouche is built for the versions you have
installed, so those need to be the ones that are running.

Then install what the build needs. Type your password when asked, and answer
`Y`:

```bash
sudo pacman -S --needed base-devel git cmake ninja extra-cmake-modules python ripgrep gettext qt6-base qt6-declarative qt6-svg qt6-tools kbookmarks kcoreaddons kfilemetadata kglobalaccel ki18n kio krunner kservice bluez-qt solid kirigami kpackage layer-shell-qt libplasma plasma-workspace plasma-activities-stats kactivitymanagerd appstream-qt kate okular ffmpegthumbs kdegraphics-thumbnailers kdeplasma-addons
```

If pacman says a package **is up to date -- skipping**, or **there is nothing
to do**, that is normal: it is already installed.

- Kate, Okular and the thumbnail packages are there because the installer's
  tests open real files with them.
- `kdeplasma-addons` isn't needed to build. It lets Search answer unit
  conversions and times in other places.

### 2. Download

This puts the code in a folder called `tettegouche` in your home folder. Use
`git`, not GitHub's Download ZIP, so that a later update is one command.

```bash
cd ~
git clone https://github.com/Good-Input-Co/tettegouche.git
cd tettegouche
```

You get the newest code. Released versions are tagged, such as `v1.2.2`.

### 3. Install

```bash
./install.sh
```

The installer checks the code, builds it and runs its tests. Then it asks for
your password, to install Tettegouche for every account on the computer. Nothing
shows as you type the password. The panel disappears for a moment while it
restarts, and your windows stay open. It ends with **Tettegouche installed**.

### 4. Put it on the panel

1. Right-click an empty part of the panel and choose **Add Widgets…**.
2. Search for **Tettegouche** and drag it onto the panel, at its left end.
3. Remove Plasma's own **Application Launcher**: right-click it and choose
   **Remove**, or remove it in the panel's edit mode. Plasma gives `Meta` to the
   first launcher on the panel, so this makes `Meta` open Search.

The dot now sits at the left end of the panel. Islands, such as the song playing,
appear right beside it, before whatever comes next on the panel.

### 5. Check it worked

- Tap the dot, or press `Meta`. Search opens, ready to type. Type the name of an
  application and press `Enter` to open it.
- Press `Meta+G`. Apps opens.
- Press `Meta+E`. Files opens, unless Dolphin has that key. "Changing the keys",
  under Controls, says how to move it.

### 6. Update

Do this after every Plasma update, and to get a newer Tettegouche:

```bash
cd ~/tettegouche
git pull
./install.sh
```

After a Plasma update, the islands for waiting applications and for Plasma's own
file transfers stop showing until you do this.

### 7. Uninstall

```bash
cd ~/tettegouche
./uninstall.sh
```

It asks for your password, takes the dot off the panel and puts Plasma's own
**Application Launcher** back where the dot was. The panel disappears for a
moment, and your windows stay open. It ends with **Tettegouche removed**.

To delete the download too, run `rm -rf ~/tettegouche`.

### If the install stops

The installer changes nothing on the system until every test has passed. Fix the
cause and run `./install.sh` again.

- **A package is missing:** run the `pacman` line in step 1 again.
- **It stops at `words-test`:** the tests need the English (US) language files,
  which some systems don't generate. Add them, then run the installer again:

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

Tettegouche works on any Plasma desktop.
[Shuffle for Plasma](https://shuffleplasma.com) is a desktop for any PC, especially
tablets, with all the parts set up to work together. It calls Tettegouche **Search**.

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

<p align="center"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/good-input-white.png"><img src="assets/readme/good-input-ink.png" alt="Good Input" width="140"></picture><br><i>Good software starts with good input.</i></p>
