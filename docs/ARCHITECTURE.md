# Architecture

How Tettegouche's two programs fit together, what each part does, and which
other programs it talks to. Read this first if you're changing the code.

- [The two programs](#the-two-programs)
- [Starting, hiding and quitting](#starting-hiding-and-quitting)
- [Keys, doors and windows](#keys-doors-and-windows)
- [Commands and D-Bus](#commands-and-d-bus)
- [The launcher's window](#the-launchers-window)
- [What each part does](#what-each-part-does)
- [Working with Kadunce](#working-with-kadunce)
- [Room on the screen](#room-on-the-screen)
- [Search](#search), [Apps](#apps), [People](#people), [Notes](#notes) and
  [recent use](#recent-use)
- [Files](#files)
- [Ambient](#ambient)
- [Settings](#settings) and [translations](#translations)
- [Look and motion](#look-and-motion)
- [What the tests cover](#what-the-tests-cover)

## The two programs

| Program | Runs | What it does |
| --- | --- | --- |
| The panel widget, a Plasma applet | As long as Plasma does | Draws the dot and Ambient, the islands of live activity beside it. Starts the launcher |
| The launcher, `tettegouche` | On demand, then hidden and ready | Draws Search, Apps, Files, Notes, Helpers and People |

Tettegouche needs none of these, and uses each one it finds:

- **Kadunce**, the card workspace
- **Gooseberry**, the notes app
- **Split Rock**, which looks after the computer. Its background program, Core,
  watches the computer and offers Helpers. Its assistant, Ask, answers questions
- **Output Browser**, for its saved sites
- **Shuffle**, a desktop built on Plasma that bundles Tettegouche. Its Bottom
  Surface holds the dock, and its Context Bar runs along the top
- the tools that fill in [related settings](RELATED-SETTINGS.md)

An installation without them is fully supported. [INPUT.md](INPUT.md) lists every
tap, click and key.

**Keep the dot in the root `PlasmoidItem`.** Plasma won't create a lone
`compactRepresentation` for this widget, so moving the dot into one makes it
disappear. Keep the root's explicit size hints too: the panel uses them to make
room. The installed SVG is only the picture in Plasma's list of widgets.

## Starting, hiding and quitting

Only one launcher runs at a time.

| When | What happens |
| --- | --- |
| Plasma starts and no launcher is running | The first widget with a dot starts one hidden, with `--ready` and its settings, a moment after the panel. The first tap then shows Search at once |
| The widget starts the launcher | It uses `KIO::CommandLauncherJob`, in a separate scope. Restarting or removing the panel leaves the launcher, Files' window and any copy running |
| You run `tettegouche` again | It passes the request to the running launcher over D-Bus and exits. If the launcher is still starting, it waits a few seconds at most. If the launcher is leaving, it takes over |
| Search closes | The window hides and the process stays, so the next open is quick. It skips workspace updates while hidden, and frees its graphics after ten minutes |
| The widget sends a request | It calls `leaveFor` first, with its current settings. A launcher started with other settings quits if it's hidden and idle, and a new one takes the request |
| A package update replaced the program | The launcher quits when it next closes. If it's already hidden and idle, the next request makes it release its D-Bus name, start the new program with the same settings and request, and quit |

- The widget finds the launcher by its D-Bus name, whoever started it.
- An open Files, Apps, Ask or People window keeps the launcher running, and so
  does a copy. The new program waits for the old one's lock.
- To make the launcher quit whenever it closes, set `StayReady=false` under
  `[Launcher]` in `tettegoucherc`. Plasma then doesn't start one early either.
  For tests, `TETTEGOUCHE_QUIT_ON_CLOSE` does the same.

## Keys, doors and windows

`Meta+G`, `Meta+E` and `Meta+N` are registered once for each Plasma process, by
whichever Tettegouche widget loaded first. They're in KDE's shortcut settings
under Tettegouche.

| Input | What it runs |
| --- | --- |
| Plasma's launcher key, usually `Meta` | Search. The widget declares `org.kde.plasma.launchermenu`, as Kickoff does |
| `Meta+G`, `Meta+E` | `--drawer apps` or `--drawer files`, or `openDrawer` on a running launcher |
| `Meta+N` | The same as the + on the quick note's island |
| Sliding from the dot to Apps, Files or Helpers | `--drawer NAME --window`, or `openWindow`. The mode opens in a separate window |
| Sliding from the dot to Notes | Gooseberry's Board action |

- Before opening a new window from the slide, Tettegouche calls Kadunce's
  `openBeside(ids)`. The window then shares the view with the card in front,
  where both fit. Without that call it opens as any other window.
- `io.github.carlsonjm.Tettegouche.Apps.desktop` runs `--drawer apps`.
- Each Files window is an ordinary window with a separate `FileBrowser`. It
  shares the launcher's QML engine
  ([FILES-CONTRACT.md](FILES-CONTRACT.md) § Files' own window).

**The name Search.** Where Shuffle is installed, Tettegouche calls itself
Search in its tooltip, widget title, launcher window and Shortcuts entry
(`src/ProductName.h`). Shuffle counts as installed if its Bottom Surface widget
is, and each process checks once as it starts. App ids, D-Bus names and settings
keys keep the Tettegouche name.

## Commands and D-Bus

A command starts the launcher, or passes the request to the one running.

| Command | Launcher call | What it opens |
| --- | --- | --- |
| `tettegouche` | `toggle()` | Search, or closes it |
| `--type` | `toggleToType()` | The same, with the cursor in the field |
| `--typed TEXT` | `typeToSearch(text)` | Search with those words typed |
| `--drawer NAME` | `openDrawer(name)` | `apps`, `files`, `notes` or `helpers` in Search |
| `--drawer NAME --window` | `openWindow(name)` | That mode in a separate window |
| `--folder PATH` | `showFolder(path)` | A folder in Files |
| `--folder PATH --window` | `openFilesWindowAt(path)` | A folder in Files' window |
| `--folder` | `openFilesWindow()` | Files' window |
| `--show-file PATH` | `showFile(path)` | A file, selected in Files |
| `--reveal PATH...` | `revealItems(paths)` | Several items, selected in their folder |
| `--properties PATH` | `showItemProperties(paths)` | An item with its Properties open |
| `--drive ID` | `showDrive(id)` | A drive, mounted first if needed |
| `--ready` | none | Nothing. It starts hidden |
| `--standalone` | none | Tells the launcher never to join Kadunce's Spread |
| `--file-manager`, `--portal` | none | Used by the D-Bus service files below |

The launcher's service and `/Launcher` interface are both
`io.github.carlsonjm.Tettegouche`. It also has `open()`, `showFolders(paths)`,
`leaveFor(settings)` and three calls for Kadunce: `dismissGuest()`,
`completeGuestLaunch(token)` and `completeGuestNavigation(slot)`.

| Signal | Meaning |
| --- | --- |
| `shown(visible)` | Search was shown or hidden |
| `showing(mode, loading)` | Which mode shows, and whether an application is starting. The dot draws this |
| `islandRequested(kind, output)` | Search asks the widget on that display to open an island, such as Layouts |

Copies and moves are at `/Activities`, interface
`io.github.carlsonjm.Tettegouche.Activities1`: `snapshot()`, `cancel(id)`,
`suspend(id)`, `resume(id)` and the signal `changed(snapshot)`.

**As the file manager.** The launcher answers `org.freedesktop.FileManager1`
only when D-Bus starts it for that name, with `--file-manager`. It keeps the
name until it quits, and leaves after five seconds if no request has shown it.
If a launcher is already running, the new process forwards each request to it
and leaves after three idle seconds.

**As the file chooser.** Every launcher also takes
`org.freedesktop.impl.portal.desktop.tettegouche`, at
`/org/freedesktop/portal/desktop`.

- If no launcher is running, D-Bus starts one hidden with `--portal`, and it
  stays ready.
- If one is running and answers to that name, the new process leaves.
- A launcher too old to have the file chooser is asked to quit once it's hidden
  and idle. The new process then takes over.
- Each request gets its reply when you choose or cancel in Files.

## The launcher's window

The launcher covers the whole display with a transparent layer-shell window and
centers its sheet in it. It never reserves room on the screen.

| When | Which part takes input |
| --- | --- |
| Search floats | The whole display |
| You drag files out of Files | The sheet only, so you can drop them on a window beside it |
| Search is inside Kadunce's Spread | The place Kadunce gave it |

- **It's in the top layer, never the overlay layer.** KWin keeps the on-screen
  keyboard in the overlay layer. A launcher there would cover the keys and take
  every touch meant for them.
- Opening it makes it active, which keeps a full-screen window from covering
  it. Notification banners draw over it.
- The on-screen keys cover part of the window and reserve no room. Qt reports
  where they are as the keyboard rectangle, and the launcher keeps its sheet
  above them.

The window uses KWin's `utility` scope. KWin treats a scope it doesn't know as a
normal window, and zooms and blurs a normal window as it opens and closes. With
`utility`, Search shows in place and at its full size from the first frame.

**Icons follow the icon theme.** Kirigami keeps the picture an icon was first drawn
with. When KDE's icon loader reports a change, `src/ThemeIcons.h` makes every icon
in each window load its picture again.

Tettegouche adds no daemon or polling loop and keeps no activity history. It
does not take over the compositor or the task manager, or hold state for other
applications.

## What each part does

| Part | Does | Doesn't do |
| --- | --- | --- |
| Tettegouche | Search, Apps, Files, related settings and Ambient. It launches applications and reads what Kadunce publishes | Look for windows in KWin, or add its window to Kadunce's saved cards |
| Kadunce | Windows, cards, stacks, focus and displays. It activates open windows, places Search in Spread, moves the cards beside it and picks the final card | Draw Search |
| Each application or KDE service | Says what it's doing and which actions it supports | Get buttons it doesn't support |
| Temperance, the status bar | Shows notifications and passing events, and their history | Show anything in Ambient, which never repeats that history |

`src/shared` holds the code that both Tettegouche and Temperance run: checking
for Shuffle, sending Configure to Shuffle Settings, and measuring a widget's
room on its panel. **Change it here.** Temperance builds from an exact copy,
which its `tools/shared.sh` records and checks.

## Working with Kadunce

Kadunce's Spread shows every window as a card, and Search can take a place
among them. The launcher asks for one each time it opens.

- It supports launcher-guest protocols 3 and 4 and workspace-context schema
  version 1, and no others. With protocol 4, Search chooses its size and tells
  Kadunce.
- It asks for the protocol once for each Kadunce on the bus.
- It never waits long. Search shows as soon as Kadunce answers, or floats after
  half a second. A place that arrives later is given back.
- If Kadunce is missing, too old or gives a bad answer, Search floats. If
  Kadunce declines and names a display, Search floats on that display.
- The list of open windows updates on Kadunce's change signals and before you
  pick a window. No timer checks it.

**Opening something already open.** Each open application in the results carries
its window's id. To bring that window forward, Tettegouche asks Kadunce to
activate that exact one. A tap uses the list read when Search opened and kept
current since. It waits for Kadunce only if that first reading hasn't arrived.

**Without Kadunce,** the list of open windows comes from Plasma's task manager,
through the `org.kde.taskmanager` QML module, so no private library is linked.
The OPEN tag, leaving open applications out of Recent and bringing a window
forward all still work. The launcher's desktop entry asks KWin for the
window-management interface this needs.

**Launching from Spread.** A new launch is a normal Plasma application job.
Search may keep its place until Kadunce sees the new window. If none appears in
time, Search comes back.

**Dragging Search sideways in Spread** sends Kadunce only how far you moved.
Kadunce decides whether to commit or cancel, and which card comes next.

**Expand.** Apps and Files ask Kadunce to expand their place if it can, and
otherwise expand as a floating window. The result looks the same: the size of
Kadunce's Active card, the card in use, or of the screen's work area.

## Room on the screen

On Wayland a screen reports its full size, so a floating launcher subtracts
Shuffle's dock and Context Bar from it.

| Part | Asked with | If there's no answer for this display |
| --- | --- | --- |
| The dock, along the bottom | `dockExtent` (version 1) on `co.goodinput.BottomSurface` | It uses the height the dock gives for the display it's on |
| The Context Bar, along the top | `clockExtent` on `co.goodinput.ContextBar` | No room is taken. If the bar is only slow to answer, the last height stays |

- The launcher reads both as it opens and when they change.
- A display where the dock says it isn't showing loses no room, so an expanded
  Search fills it. The same goes for a display with no bar.
- Without a Bottom Surface on the bus, the work area is what the screen reports.

Modes opened from Search's pills start at Search's size, or as a card in
Spread. Modes opened with `openDrawer`, as `Meta+G` and `Meta+E` do, fill the
screen. Expand switches between the two, and moving between Apps and Files keeps
the size you chose.

## Search

Search combines a fixed list of KRunner providers with a ranking of
Tettegouche's (`src/SearchPolicy.h`, `src/OmniResults.h`).
[SEARCH-CONTRACT.md](SEARCH-CONTRACT.md) covers what it lists, how it orders
results, and each mode.

## Apps

Apps lists the visible applications from `KApplicationTrader`.

- **Keeping up to date.** It reads the list again when KDE says it changed. KDE
  can miss a change, so Apps also compares when the list was written, once an
  install settles and each time Search opens.
- **Order.** Apps sorts by name, by use, or by when each application arrived.
  The choice is saved in Tettegouche's settings.
- **Use** is KDE's score and last use, summed over every activity. Apps reads it
  again each time it opens in that order.
- **Arrival** is when Apps first saw the application, saved by desktop file id,
  because an update changes the file's dates. Applications already there when
  Apps began counting are under Older.
- **Sections.** By name, there's one run, with each folder at its name's place.
  By use or arrival, there are sections by date.
- **Folders** are saved in the settings as `{id, name, apps}`, by desktop file
  id, with the ids of open folders. A folder shows while two or more of its
  applications are installed and not hidden.
- **Drawing.** The catalog is one list of rows: a section, a folder, an
  application, or an application in an open folder. `AppsGrid.qml` puts sections
  on separate lines, and an open folder's applications under its tile's line.
- **Launching** uses `KIO::ApplicationLauncherJob` and tells KDE's activity
  service. Tettegouche looks for a window that's already open first.
- **Edit Application…** opens KDE's menu editor with the desktop file id. The
  editor saves your copy of the entry, and Apps reads it like any other.

What you drag out of Apps carries these types:

| You drag | It carries | Who reads it |
| --- | --- | --- |
| An application | Its desktop file, and `application/x-tettegouche-application` with its id | Another tile, to make a folder |
| A folder | Its applications' desktop files, and `application/x-tettegouche-folder` with `{"name": …}` | Shuffle's dock, to pin one folder. Any other launcher pins the applications one by one |

## Voice

`VoiceClient` runs the optional voice package's program. Only that program opens a
microphone, and only once asked. `PearlVoice` runs it for the microphone beside the
dot, and `VoiceHold` for the one in Search's field. [VOICE.md](VOICE.md) has the rest.

## People

`PeopleClient` runs a people provider: a command named `good-input-people`, on
the path or in `~/.local/bin`. Tettegouche installs one from `people/`. It's
plain Python and needs nothing else.

- It reads the contact cards KDE Connect saves in `~/.local/share/kpeoplevcard`,
  or the folder named in `GOOD_INPUT_PEOPLE_CARDS`.
- It joins cards into one person only when they share a number or an address. A
  shared name is only a suggestion.
- What you decide is saved in
  `~/.local/share/good-input-people/decisions.json`, by number or address, so
  the people can always be rebuilt from the cards.

Tettegouche runs the command once for each question and reads back one JSON
object. An answer to an older question is dropped.

| Command | Answers with |
| --- | --- |
| `people WORDS` | The people those words find |
| `person ID` | One person's page |
| `join ID OTHER`, `not-same ID OTHER`, `separate ID` | The person after your decision |

A number or address goes to the application KDE names for it, as an `sms:`,
`tel:` or `mailto:` address.

## Notes

- `NotesDoor` looks for Gooseberry's Capture action each time Search opens.
- `QuickNote` uses Gooseberry's quick-note interface on the session bus.
- `NotesPane` draws the board and a note's page in Search's window, with the
  same mode state, motion and window hand-off as Apps and Files.
- With an older Gooseberry, `NotesDoor` runs the Capture action with
  `KIO::ApplicationLauncherJob` instead
  ([SEARCH-CONTRACT.md](SEARCH-CONTRACT.md) § Notes).

## Recent use

`RecentUse` reads KDE's record of use through PlasmaActivitiesStats when Search
opens, for the first screen ([SEARCH-CONTRACT.md](SEARCH-CONTRACT.md) § First
screen). It leaves some things out, using what other programs report:

| What it asks | Where the answer comes from |
| --- | --- |
| What the dock pins | `pinnedApplications`, from Shuffle's Bottom Surface |
| What is open | Kadunce's workspace context |
| Whether the screen is being shared | The desktop portal's status item |

Each is optional. If one is missing, nothing is left out because of it. The dock's
answer also tells an application's sheet in Apps whether to offer Pin to dock.

**Files that may be slow to answer.** A recent file on this computer's own drives is
checked right away. One on a network drive, a drive mounted on demand or a place
that a program provides is checked through KIO:

- `DistantPlaces` spots such a place from the system's list of mounts and the
  path's name. It never touches the place to find out.
- KIO gets one question at a time for each place, and the file shows once there's an
  answer. While a place stays silent, its other files aren't checked and don't show.
- A file there that you find by typing is listed because KDE says it exists.

The other calls between Tettegouche and Shuffle's dock:

| For | Used by | Call or file |
| --- | --- | --- |
| Pinning an application | Apps | `pinApplication`, `unpinApplication` |
| Pinning a saved layout | The Layouts island, through `DockLayoutPins` | `pinnedLayouts`, `pinLayout`, `unpinLayout` |
| Opening the Layouts island from the dock | The widget | The signal `layoutsRequested` |
| How folders look in Apps | `DockFolderLook` | Folder look in `shuffledockrc`, and the main color in `shufflelookrc`. Changes apply right away |

Without the dock, Tettegouche offers no pinning and draws a folder as a badge.

## Files

[FILES-CONTRACT.md](FILES-CONTRACT.md) describes how Files behaves and the rules
that keep files safe.

| Part | What it does |
| --- | --- |
| `FileBrowser` | Folders, Recent, search inside a folder, tabs, selection, clipboard, Properties and KIO jobs |
| `FileQuestions` | Answers what KIO asks during a copy |
| `FilesPane.qml` | Draws it all |
| `FileDevices` | Drives from Solid, with mount and eject. Phones by cable through kio-fuse, or through KDE Connect |
| `FileThumbnails` | Thumbnails, from KDE's previews |
| `FileDetails` | A file's details, from KDE's metadata readers |

## Ambient

One activity model runs in each Plasma process and every widget shares it.
[AMBIENT-CONTRACT.md](AMBIENT-CONTRACT.md) lists its sources and says when an
island shows, how wide it is and what it can do.

- **Waiting applications** come from Plasma's window list (libtaskmanager), in
  the same process as Plasma's task manager. Ambient asks that list, not
  Kadunce, to bring a window forward. It never reads windows from KWin.
- **The quick note's island** comes from `NotesIslandProvider`, which reads
  Gooseberry's pinned note and never starts Gooseberry to do it. A tap opens
  Gooseberry's card. Search's Notes opens only if Gooseberry can't take it.
- **Terminals** come from `TerminalProvider`, which starts them and asks Kadunce to
  hold, show, fold and release their windows. `TerminalJobs` finds what each runs
  from the processes on its terminal. `TerminalControls.qml` draws the lock and the
  rest over the window.
- **`AmbientSurface.qml`** draws the islands. They're clear over the panel. When
  the panel sets Plasma's `ContainmentPrefersOpaqueBackground` hint, they use
  the Plasma style's background, black on a dark style.
- **`IslandRoom.js`** decides which parts of each island fit.
- **`DriveRules.h`** holds KDE's rule for what counts as a drive. Files uses it
  too.
- **An open island** is a separate clear window over the whole display, in the
  top layer like the launcher's. `AmbientIsland.qml` grows the island into its
  card. It takes the keyboard so `Esc` can close it, and is destroyed as it
  closes.
- **From Search,** `islandRequested` opens an island such as Layouts on the
  widget of the named display. It uses the shared `CoreFactProvider` to talk to
  Split Rock's Core.

With nothing to show, Ambient shows no island. Two environment variables help
with tests:

| Variable | Effect |
| --- | --- |
| `TETTE_AMBIENT_FIXTURE=transfer-media` | Shows one sample transfer and one media row instead of live activity. `paused` shows the media paused |
| `TETTE_AMBIENT_WITHOUT_NOTES` | Leaves out the quick note's island, as if Gooseberry weren't installed. Tests then count the same islands on any machine |

## Settings

The widget has a settings page that works everywhere. Where Shuffle Settings is
installed (`co.goodinput.Shuffle.Settings`), Configure opens that instead, with
`search` as its one argument.

Tettegouche looks for it at each press, so one build covers both. If a Plasma
version connects Configure another way, the widget's page opens and the log says
so. The panel test checks both against the Plasma it builds with.

The detail rows under a setting in the results are described in
[RELATED-SETTINGS.md](RELATED-SETTINGS.md).

## Translations

| Catalog | Used by |
| --- | --- |
| `tettegouche` | The launcher |
| `plasma_applet_co.goodinput.tettegouche` | The widget and Ambient |

QML names its catalog with a `KI18nContext`, so tests load the same words. Run
`tools/extract-messages.sh` to write the templates. A translation is
`po/<language>/<catalog>.po`, and the build installs it. Sizes, numbers and
plurals follow the language.

## Look and motion

**The dot is our logo.** Don't redraw it or swap in another icon.

| Part | Value |
| --- | --- |
| Color | Ghost White, `#F8F8FF`, lit from above and a shade deeper at its lower edge |
| Size | 20 px, in a 44 px touch square at the panel's start |
| While Search is open | It clears into a 28 px ring with a 2 px edge, holding the mode's mark, or a small dot on the first screen |

A host, meaning a desktop that places the widget, can set `pearlLook` to draw
Lucide's search glyph instead, at the same size, place and color. It keeps the
touch square and gets a thin ring round it while Search is open
([AMBIENT-CONTRACT.md](AMBIENT-CONTRACT.md) § Host settings).

**Colors** come only from the theme: the Plasma style's colors if it has any,
otherwise the window's color scheme (`qml/SearchColors.qml`,
`applet/AmbientColors.qml`).

- **On a dark style,** Search and Files use built-in dark values, tinted as far
  as the style's background leans from gray. Ambient uses its values untinted.
- **On a light style,** background and text are the theme's. Every wash,
  control and line is that text color laid over the background.
- **When the colors change,** the launcher sends itself a palette change, so
  Search and Files repaint at once. It has to: it uses the style's `colors` file
  as its color scheme, and Plasma's call (`KGlobalSettings.notifyChange`) skips a
  program that does.
- The dot, a note's paper and a recording's red dot never change color.

**Shapes and controls:**

- A pill does something. A rounded box holds information.
- Corners are 10 px for anything inside the launcher's sheet, and for the sheet
  as a card in Spread. They're 12 px for things that float: the floating sheet,
  menus and the open island.
- A pressed control is a gray pill, or a circle for a glyph alone.
- Menus and questions stay inside the sheet they open in, use its colors, and
  have rows a finger can hit. A question names its action ("Move to Trash") and
  darkens only the sheet.
- Glyphs come from a pinned copy of Lucide
  ([THIRD_PARTY.md](../assets/icons/THIRD_PARTY.md)). They're Ghost White, or the
  theme's text color on a light background. Applications, files and devices keep
  their icons.
- Labels use sentence case. OPEN is the only word in capitals.

**Motion:**

- Motion explains a change of state or place, and can be interrupted. It never
  shows progress or success that a source hasn't reported.
- Speed follows Plasma's animation setting, through Kirigami's durations.
- Search opening, and an island arriving or leaving, keep a fixed speed. If
  animations are off, they only fade.
- Opening moves only the sheet's opacity and position. The first screen is laid
  out before the window shows, so its first frame is already the right one.

## What the tests cover

- **Native tests:** the launcher against a stand-in Kadunce on a private bus,
  with and without Plasma's window list; search ranking; the workspace schema;
  Files; related settings; each activity source; and icon drawing.
- **QML and private-bus tests:** the launcher's controls, Ambient, the widget's
  size and input in a panel, and the installed package.
- **The words test** draws Files with test catalogs that mark every phrase, and
  fails on any word that didn't come from a catalog.

Tests use temporary files, and never write or delete your real ones.

## Known issues

- A one-pixel line reported below Ghostty's window can make a floating Plasma
  panel go flat. Nobody has confirmed which program causes it.
