# How Search works

What Search can list, how it orders results, what opening one does, and how each
of its modes behaves. For the taps, clicks and keys, see [INPUT.md](INPUT.md).
For how the launcher runs, see [ARCHITECTURE.md](ARCHITECTURE.md).

- [What Search can list](#what-search-can-list), with [settings
  apps](#settings-providers) and [saved layouts](#layouts)
- [How results are chosen and ordered](#how-results-are-chosen-and-ordered)
- [Merging duplicate results](#merging-duplicate-results)
- [Keeping the list still](#keeping-the-list-still)
- [What opening a result does](#what-opening-a-result-does)
- [Modes](#modes)
- [First screen](#first-screen), with [Helpers](#helpers), [Ask](#ask),
  [People](#people), [Notes](#notes) and [Quick actions](#quick-actions)
- [Size, position and motion](#size-position-and-motion)
- [Settings](#settings)

Search uses these programs if they're installed, and works without them:

- **Kadunce**, the card workspace. Spread is its view of every window as a card
- **Gooseberry**, for notes
- **Split Rock**, for looking after the computer, with its Core and Ask
- **Output Browser**, for saved sites
- **Shuffle**, the desktop that bundles them, with a dock and Shuffle Settings

## What Search can list

| Source | What it adds |
| --- | --- |
| KDE's applications and services | Installed applications |
| Baloo, KDE's file index, and recent documents | Files and folders |
| KDE's settings pages, or a [settings app](#settings-providers) | Settings |
| KDE's calculator, unit converter and time zones | Sums, conversions, and times in other places |
| Gooseberry, while it's running | Up to five [notes](#notes) |
| Split Rock's Core | Facts such as "Storage · 91% full", Helpers such as Free up space, and [saved layouts](#layouts) |

Search never lists shell commands, session or kill actions, browser history or
online results. It can only rank what KDE's providers return.

**Facts and Helpers** are found by the start of one of their words, or by a
query that contains one, from three letters. Search uses what Core last sent, so
typing asks Core nothing. Opening one asks Core to show its card, and a card
changes nothing until you say yes on it. Install an app receives what you typed,
so `install pdf editor` opens it already searching.

### Settings providers

A settings app can add its pages to Search through a KRunner D-Bus plugin.
Shuffle Settings does. Search needs no part of the app to build or run.

The plugin's desktop entry says:

| Key | Value |
| --- | --- |
| `X-Tettegouche-Settings` | `true` |
| `X-Tettegouche-Settings-Application` | The app's desktop file, such as `co.goodinput.Shuffle.Settings.desktop` |

KRunner drops keys it doesn't know, so Search reads these from the entry file.

The plugin gives each row a score for how well it fits:

| Score | Meaning |
| --- | --- |
| 1 | The page's name, typed whole |
| 0.9 | A name containing the words |
| 0.8 or 0.7 | A page found by its other words |
| Lower | A guess from a question's main words, so `dark mode` finds the Appearance page |

- A page named exactly what you typed ("Sound") comes before an application
  found only by its search words, such as Volume Control. An application with
  exactly that name still comes first.
- A row whose id contains a `kcm_` word stands for that KDE page, and replaces
  KDE's row for it.
- While such an app is installed, every KDE page Search finds opens through it.
  Search starts it with `--module` and the page's name, and it opens its page or
  KDE's. Without one, KDE's pages open in System Settings.

### Layouts

A saved layout is a named set of open applications that Split Rock's Core can
bring back. Search holds the list Core last sent (`Layouts()`), and reads it
again on `LayoutsChanged`.

| Result | Found by | Reads |
| --- | --- | --- |
| **Layouts** | `layout`, `layouts`, `desk` or `save layout`, or the start of one, from three letters. Never `desktop` | "2 saved", or "Save what's open as a layout" with none |
| **Each saved layout** | The start of its name or of a word in it, from three letters. A shorter name must be typed whole | "Open your Coding layout", with its applications beneath ("Ghostty, Claude · Zen") and an Open pill |

- Each layout's icon is a small map of its displays with their windows, 32 px
  across (`qml/LayoutMark.qml`). If no window was in view, it shows a column for
  each group.
- Opening a saved layout calls Core's `OpenLayout`. Core starts what isn't
  running, Kadunce moves the rest into place, nothing is closed, and Search
  closes.
- Opening Layouts closes Search and sends `islandRequested`. The widget on that
  display opens the Layouts island
  ([AMBIENT-CONTRACT.md](AMBIENT-CONTRACT.md) § Layouts). The island is never a
  window, so it can't become part of a layout you save.
- Without Split Rock, or with a Core that has no `Layouts()`, there are no
  layout results.

## How results are chosen and ordered

Every ranking rule is general, and tested against unrelated examples. **Never
tune the ranking for one query or one application.**

**1. Search decides which files may be listed.** It has two scopes:

| Everyday, the default, leaves out | All files |
| --- | --- |
| Any file or folder match shorter than three characters | Lists them |
| Files in a Git repository | Lists them |
| What a browser or application keeps in its profile: any folder under one that holds `Local State`, `Secure Preferences` or `prefs.js`, plus caches, site storage and crash reports | Lists them |
| Build output, packages, and source or configuration files, unless you type the extension | Lists them |
| Folders on your quiet list, set in Search. It starts as `Documents/Design Library`, if that folder exists | Lists them |

Neither scope reaches files KDE hasn't indexed, and neither lists a file that's
gone. Search never scans files' contents.

**2. The best match comes first:**

1. The exact name. Another name for a setting or application, typed whole,
   counts too, such as `wifi` or `task manager`
2. The start of another name, or an application's search words, from three
   letters
3. The start of the name
4. Words in the name
5. Words in the description

Anything else is left out. Matching ignores case, spaces, hyphens and
underscores, and looks for the starts of words rather than scattered letters.
When two results match equally well, applications come before settings and other
tools. Search doesn't learn from use.

**3. Some kinds of result have a fixed place:**

- Sums, conversions and times count as an exact match.
- **Core's facts, Helpers and layouts** come above every file and folder. Only
  an application named exactly what you typed comes before them. So `update`
  means the Helper, not a folder called update. The Helper whose whole name you typed
  comes before a setting with that name, and the setting before the other Helpers.
- **Files and folders** follow every application, setting, Helper and sum. So a
  folder called settings never comes before Settings. A file you name in full,
  with its extension, isn't held back. If two files match equally well, the one
  in fewer folders comes first.
- **Files found only by the words inside them** follow every file found by name,
  and need three characters. Everyday lists only written documents: PDF, Word,
  Excel, PowerPoint, LibreOffice, RTF and EPUB, outside hidden folders.
- **Notes** come last, because Notes has a separate search. A note is ranked
  by its first words, or as a description match if the words are further in.

**4. The names Windows uses** find the application that does that job here,
wherever it's installed, even if KDE's search wouldn't list it:

| Typed | Opens |
| --- | --- |
| `control panel` | System Settings |
| `task manager` | System Monitor |
| `file explorer`, `windows explorer`, `this pc`, `my computer` | Dolphin |
| `device manager` | Info Center |

These count once you begin the second word: `file e` finds Dolphin, and `file`
still means files.

**5. The web is separate.** Enter searches the web only when nothing was found,
or when the only results are documents found by the words inside them and you
haven't picked one. A note listed after those documents doesn't change that. A
line below the results always offers the web search.

Examples to check a change against:

| Query | Expected |
| --- | --- |
| `wi` | Winetricks before Wi-Fi, and Wi-Fi before Window Manager |
| `so` | Sound and other short matches stay mixed |
| `soun` | The Sound setting before a file starting with Soundcloud |
| `soundcloud` | The exact name Soundcloud before Sound |
| `sound.png` | That file before unrelated settings |
| `task manager` | System Monitor before any file or folder of that name |
| Words that match nothing | No made-up result, only the web search |

## Merging duplicate results

- Two results for the same file path become one. Files with the same name in
  different places stay separate, and Search doesn't follow symbolic links.
- Two results for the same application become one, by desktop file id.
- A `kcm_*.desktop` shortcut merges with the KDE settings page it opens. The
  page is kept, so its detail rows stay with it.
- A matching title alone never merges two results.
- Two installed applications with the same name stay separate, and each says
  where it came from: "Music Player · Flatpak", "Music Player · System package",
  "Snap", or "Installed for you" for one in your own folder.

**Rows under a result** are a setting's details, or the actions for an
application or file. They aren't ranked. Actions show only while their result
is highlighted. `Down` and `Up` treat a result and its rows as one stop, `Right`
goes in and `Left` comes back. Opening a detail row first checks that it's still
there, then opens its settings page.

## Keeping the list still

- Once you move the highlight or press a result, the list stops reordering.
- Results that arrive late go below. A newer row for the same thing keeps its
  place.
- Enter opens the thing you chose, not whatever is now at that row. If it has
  disappeared, Enter does nothing.
- A new query, or a change of scope, starts over.

## What opening a result does

| Result | What happens |
| --- | --- |
| An application that's open | Its exact window comes forward |
| An application that isn't, a file or a setting | KDE's provider or the checked settings page opens it |
| The web search | Search opens a DuckDuckGo address in your default browser |
| A Helper, or a fact from Core | Core opens it in Split Rock, in front of the window you were using |
| A settings page | The settings app opens it in front of the window you were using, whether it was open or not |

- **Typing alone never opens the browser or changes a setting.** Search changes
  a setting only through a [quick action](#quick-actions), after Enter or a tap
  on a row that says what it will do. The row then offers Undo.
- Before it asks Core, or opens a settings page, Search asks KWin for a token
  for Split Rock or the settings app, while its own window still has the focus. Without one, KWin keeps a new window behind the
  one in use. Search waits at most 300 ms for the token, and asks Core anyway.
- What you type is encoded in the web address, and never run as a command.
- Search asks Firefox, Zen, LibreWolf and Floorp for a new tab. In any other
  browser, the browser decides.

## Modes

A row of modes runs along the top of Search on every screen, above the field:

| Mode | Shown when |
| --- | --- |
| The dot, always first | Always. It goes to the first screen and keeps what you typed |
| Apps | Always |
| Files | Unless `showFilesPill` is off |
| Notes | Gooseberry is installed with its Capture action |
| People | The setting is on and a people provider is installed |
| Helpers, or Ask | Split Rock's Core lists Helpers. It's called Ask where Split Rock's Ask is installed |

`modeOrder` changes the order of everything after the dot. A highlight sits
under the current mode and slides to the next.

The window's buttons are at the other end of the row:

| Button | Shown | What it does |
| --- | --- | --- |
| Expand | In every mode, not on the first screen | Fills the screen, or goes back. Returning to the first screen also goes back |
| Pop out | In every mode | Opens that mode in a separate window |
| Close | Always, last | Closes Search |

**Separate windows.** Apps, Ask and People each have an application id
(`io.github.carlsonjm.Tettegouche.Apps`, `.Ask`, `.People`) and an icon, so
Kadunce gives each a card. In Spread, the window takes Search's place, as Files'
does.

- The window has Search's field, with what you typed, in its top bar
  ([topbar/README.md](../topbar/README.md)) in place of a title bar.
- Opening something leaves the window open. `Esc` with nothing typed closes it.
- Sliding from the panel's dot opens Apps and Ask in these windows with nothing
  typed, or brings an open one forward.
- Ask's window shows the answer and the Helpers that match. Its tiles keep the
  rows they have in Search, centered.

**The field** stays the same size and in the same place on every screen. Before
you type, it reads:

| Screen | Words in the field |
| --- | --- |
| First screen | "Just type" |
| Apps, Files, Notes, People | "Find an app", "Find a file", "Find a note", "Find a person" |
| Helpers | "Look over the computer, free up space…" |
| Ask | "Find a Helper or Ask a question" |

## First screen

Before you type, Search shows up to four sections under the field. Typing
replaces them with results.

| Section | What it holds | Setting |
| --- | --- | --- |
| Recent apps | Eight icons with their names, newest first | `recentApps` |
| Favorites | Output Browser's favorite sites, as one or two rows of pills | `savedFavorites` |
| Shelves | Output Browser's shelves of saved sites, as one or two rows of cards | `savedShelves` |
| Recent files | Eight cards in two rows of four, each with a picture or icon, its name, its folder and when you used it | `recentFiles` |

- All four are on by default, and `sectionOrder` sets their order. A section
  missing from that list keeps its usual place.
- Recent apps and Recent files end their headings with See all, which opens Apps
  or Files.
- A narrow sheet shows fewer applications and fewer columns, never smaller ones.
- A recent section with nothing to show says so in a line and keeps its room.
- With both recent sections off, Search reads no record of use.

**Where recent use comes from.** Search reads KDE's record for the current
activity each time it opens, and adds what it starts or opens. Plasma's privacy
setting decides what is kept.

| Recent apps leaves out | Recent files leaves out |
| --- | --- |
| Applications that are open or pinned in Shuffle's dock | Files that no longer exist |
| Applications hidden from Apps or from menus | Folders and hidden files |
| Tettegouche | Anything on another computer |

**While the screen is shared or recorded, both recent sections are empty,** so
no file's name is on show. The modes stay.

**Saved sites.** Output Browser writes your favorites and shelves for the
current Space to `$XDG_DATA_HOME/output-browser-gecko/saved-sites.json`.

- Search reads the file when it starts and whenever the browser changes it. It
  never writes to it.
- Without the file, or with nothing saved, the section doesn't show.
- Only addresses a browser opens are offered.
- One site opens through `output-browser-gecko.desktop`. A group opens with
  `output-browser-gecko --group <name> <address>...`, never through a shell.
- Opening anything closes Search. Opened shelves and folders are closed again
  the next time Search opens.

| Saved item | How it looks | What a tap does |
| --- | --- | --- |
| Site | A pill with its picture and name. The mark is 18 px | Opens it |
| Site shown in the browser as a picture alone (`o` in the file) | A round tile. A screen reader still reads its name | Opens it |
| Site with no picture | A round tile with the first letter, in a color made from the address | Opens it |
| Favorites folder | A pill | Shows its sites, with a pill to go back |
| Saved tab group (`gr` in the file, color in `c` as `#rrggbb`) | One pill with the first site's mark, the name and the number of sites, and two cards in the group's color behind | Opens the sites as a group |
| Shelf | A card with up to eight marks, the shelf's name and its number of sites. Pointing at a mark, or holding it, shows its name | A mark opens its site. The card's name opens the shelf |

An opened shelf shows its sites and folders as pills, up to six rows a page. It
has a Back button and "Open all as a group", which includes sites in its
folders. Shelves fit eight cards to a page. Slide to change pages; dots at the
end of the heading show which page you're on.

"All saved sites", at the end of the Favorites heading, opens the browser's page
of them.

### Helpers

Helpers are Split Rock's upkeep tools, such as Check for updates, Free up space
and Health check. The Helpers mode shows them as tiles, so you don't have to
remember a name.

- **Size:** each tile is 80 px high, with its icon and name centered. Seven fill a
  row, 12 px apart, or fewer in a narrow window. One row and the line under it
  are as tall as Recent apps, so Search keeps its size between Home and Ask.
- **Two groups:** one row shows, and the rest are one click below. A button on the
  line under the row says how many, such as "7 more". It opens them in place and
  then reads Less. They start closed each time. If they don't all fit, the tiles
  scroll.
- **With the on-screen keys up,** Search moves up until the first row and its line
  are clear. What's below scrolls.
- **Updates:** Core says when its Helpers change, and the tiles follow.

**The first row,** until you change it, holds the first seven of these that are on
your computer: Check for updates, Add the app store, Install an app, Your apps,
Free up space, Tidy up Downloads, Health check and Layouts. Add the app store is
there only if you have none. The others follow in Core's order, then Quick actions,
then Settings.

**Edit,** at the end of the line, names the two groups Shown and One click below.

- Tap a tile to move it to the other group, or drag it anywhere in either. One tile
  always stays in the first row. Done or `Esc` ends it.
- Each change is saved as you make it, in Search's settings (`helpersUpFront` and
  `helpersBelow`). Ask's own window follows.
- Put back shows once you've changed something. It returns to the usual order.
- A Helper you never placed goes to the end of the second group, so an update never
  changes your row. One that goes away for a while keeps its place.

**A Helper that needs you.** If a Helper in the second group has something serious
to say (its fact's level is `island`), the line names it with a triangle and Core's
words: "Free up space 95% full". A tap opens it. The line names up to three. The
button has a triangle if there are more. The tile has one too, in either group. The
row never changes order for this.

**A new Helper.** The button names it once, "Backup is new". Its tile has a dot until
you've opened the second group and closed it again (`helpersKnown`).

**A Helper with nothing to do.** Core can mark one `aside`, such as Bring your things
when nothing is left to bring. It has no tile and isn't counted. Typing still finds
it, and Edit lists it last. A tap or a drag there gives it a lasting place.

| Tile | What it opens |
| --- | --- |
| A Helper | Its card, through Core. Search closes |
| Layouts, if Core saves layouts | The Layouts island. Search closes |
| Quick actions | The Quick actions island. Search closes |
| Settings | Shuffle Settings where it's installed, otherwise System Settings |

**The Quick actions island** lists each action with an example, such as "keep
awake 1h", and a Try pill. It leaves out actions you've turned off, and scrolls
if it's taller than the screen allows. Try, or a tap on the row, opens Search
with those words typed. Close or a tap outside closes it. Typing `quick actions`
in Search opens the same island.

**Typing** in this mode lists only Helpers and never searches the web. Enter
with nothing typed opens the first tile shown. `Esc` or the dot goes back.

Without Core, or while it lists no Helpers, there's no pill. Turning the pill
off also removes Helpers from the dot's slide, but typing on the first screen
still finds them.

While the pill shows, Apps leaves out Split Rock's own launcher entry, Helpers,
because both open the same tools. Typing its name still finds it. Without the pill,
Apps lists it.

#### Ask

Ask is Split Rock's assistant, which answers questions on this computer. Where
it's installed, the mode, its place on the dot's slide and its window are named
Ask. With nothing typed, it shows the same Helpers tiles.

**When a question is sent.** Three words or more, or words ending in "?", count
as a question. Search sends it once typing pauses for 0.7 seconds, or at once on
Enter if nothing is listed. One or two words without a question mark are never
sent.

**The answer** appears in a box above the list. Below it come the Helpers the
answer names, then the Helpers and settings pages your words find. Install an
app opens searching for the application the answer named.

| State | The box says | The line beneath |
| --- | --- | --- |
| Working | "Looking into it…" | "On this computer · an answer can take up to a minute" |
| Answered | The answer | "Answered on this computer · nothing changes until you open a Helper" |
| It read your applications, such as Notes | The answer | "On this computer · Read: " and what it read |
| It suggests writing something | The answer, then a Do it card | "Answered on this computer · nothing changes until you tap Do it" |
| It names a note | The answer, then one Open pill for each note | "Answered on this computer · the note opens in Notes" |
| It passed the question to Codex | The answer says so | "From this computer · Codex answers in its own window" |
| Off | "Ask is switched off in Settings." | |
| Stopped or failed | "Ask couldn't answer this time. The Helpers below still can." | |

**An answer never changes anything.** Something changes only when you tap Do it,
or use a Helper or setting.

- **Do it.** The card shows what it does and the first words it will write.
  Your tap sends the card's token once to Split Rock's broker (`Run` at
  `io.github.carlsonjm.splitrock.Broker`, `/Broker`). The pill then says "Done",
  or "Didn't work" with the reason. Search never shows a card that would run a
  settings command.
- **Notes.** Ask sends Search only a note's id and title, never its words. A tap
  calls Gooseberry's `OpenNote`
  (`io.github.carlsonjm.gooseberry`, `/QuickNote`), and Search closes.
- **Codex,** if it's signed in, is offered as an Ask Codex row after the answer.
  Only your tap sends the question to Codex's window. If you turned on "Hand
  bigger questions to Codex" in Settings, Ask passes on a bigger question
  without the row. If Codex is signed out, there's no row, and the answer says
  where to sign in.

**Before the model is downloaded,** your first question gets a setup box
instead. It names the model, its size and who made it, and says that it runs on
this computer and that nothing you ask leaves it.

| Button | Shown | What it does |
| --- | --- | --- |
| Download, with the model's name | llama.cpp, which runs the model, is installed | Downloads it. A bar shows progress, and your question is answered when it finishes if Search is still open |
| Install llama.cpp | It isn't | Opens Install an app at llama.cpp. Search closes |
| Codex only | Codex is installed | Skips the model from then on. Each question waits until you tap Ask Codex or press Enter. Codex asks you to sign in if needed. The safety check still runs on this computer |
| Not now | Always | Hides the box until you clear the field |

Leaving the mode or closing Search stops the question.

| Part of the box | Size |
| --- | --- |
| Corners, padding | 10 px, 12 by 16 px |
| Heading, words, line beneath | 17, 16 and 13 px |
| Buttons, and the Do it pill | 40 px tall and 8 px apart, and 32 px tall |
| Progress bar | 4 px tall |

### People

People finds a person and hands their number or address to the right
application. It's off by default: turn on "Show the People pill when a people
provider is installed". The provider, a command described in
[ARCHITECTURE.md](ARCHITECTURE.md) § People, keeps the people. Search keeps none.

- **The list** shows each person's initials, name, and how many numbers and
  addresses they have.
- **Typing** searches people only: by the start of a name, a number or an
  address. It never searches applications, files or the web.
- **A person's page** lists each number and address with Copy, and Text, Call or
  Email where an application takes it. These hand it over and close Search. An
  application counts even if it's hidden from menus.
- **KDE Connect** takes a text or call to the paired phone. If there are several
  phones, or none, KDE Connect asks. The phone then offers to write or call.
  **Search never sends a message or places a call.**
- **Possible duplicates.** If the provider suggests a match, the page asks
  whether it's the same person, with Join and Not the same. A person made from
  several contact cards has Separate these cards.
- `Esc` or ‹ People goes back to the list, and `Esc` again to the first screen.

### Notes

Notes shows Gooseberry's notes inside Search. Gooseberry keeps the notes, and
Search loads none of its code. Search looks for
`io.github.carlsonjm.Gooseberry.desktop` with its Capture action each time it
opens, and when KDE's application list changes.

**The board** is the first thing you see: the field, a row of filters, and the
notes.

- **Filters,** in order: Everything, the current day's, On windows, each folder,
  and Tucked away. Folders are ordered by their newest note.
- **Groups.** Everything and each folder group notes by the current day, On
  windows, and Notes. A note changed or due that day is in the first group.
  Tucked-away notes show only under their filter.
- **Each note** has its color, its first words, and a line with its reminder
  time, its folder, and the window it's stuck to or when it changed.
- **Typing** lists the notes with those words, underlined, then any folder whose
  name has them.
- **Enter,** or New note, starts a note with the words typed. `Up` and `Down`
  pick one to open instead.

**Opening a note** passes it to Gooseberry's card (`OpenOnCard`) and closes
Search. ‹ Notes on the card comes back (`Back`), at the size Notes had.
A Gooseberry with only `OpenNote` opens it with no way back. If its card can't
take the note, the note opens on a page in Search.

**The page in Search** is paper in the note's color, with dark ink. It's saved
half a second after you pause, at least every three seconds while you type, and
as it closes. Gooseberry writes each change before it replies.

| Control | What it offers |
| --- | --- |
| The color dot | The five colors |
| The folder's name | Gooseberry's folders, and a field for a new one. An older Gooseberry without folders gets its Belongs to choices |
| The window's name | The windows Gooseberry lists, and Don't stick to a window |
| Checklist | Turns the note into a checklist and back, where Gooseberry offers it |
| Remind | Gooseberry's times, Pick a time, and No reminder if one is set, where Gooseberry offers it |
| More, on a saved note | Copy all, Pin or Unpin where offered, Tuck away and Remove |

- A choice closes its row. `Esc` closes an open row first, then the page.
- Back and `Esc` return to the board, and the note stays open to continue.
- Tuck away and Remove return to the board, or close Search if you opened the
  note straight onto its page.

**Expand** fills the screen and Notes stays in Search. **Pop out** opens
Gooseberry's board window on the note, in Search's place. If the board hasn't
appeared in ten seconds, the note stays as it was. In Spread it's awaited like
any launch. Over an Active card, Search fades once the board has drawn.

**Notes among the results.** From two letters, Search asks a running Gooseberry
for up to five notes (`Find`). Each shows its first words, the line that
matched, and its folder or window. A tap opens it on Gooseberry's card. Search
never starts Gooseberry for this and never waits for it.

The D-Bus interface is Gooseberry's quick-note interface, version 1. Its
`docs/DESKTOP.md` § The quick note in Search describes it. An older Gooseberry
without it gets its Capture action, and Search closes.

### Quick actions

Type what you want done, and Search offers to do it, in a row above the results.
It reads fixed phrases with no model and no network, so a phrase means the same
on every computer. `src/QuickActions.h` has the exact patterns.

| Action | Phrases | Needs |
| --- | --- | --- |
| Reminder | `remind me` or `reminder`, then the words, with or without `to`, `about` or `that` | Gooseberry |
| Note | `note` or `new note`, then a colon and the words, or at least two words. `note taking` still finds applications | Gooseberry |
| Do not disturb | `do not disturb`, `don't disturb` or `dnd`, alone or with `on`, `off` or an end | Nothing else. It's Plasma's timed setting, so it ends even with Search closed |
| Bluetooth | `bluetooth on` or `bluetooth off`, or with `turn`. `bluetooth` alone finds its settings | A Bluetooth adapter |
| Keep awake | `keep awake`, `keep the screen awake`, `keep the computer awake` or `stay awake`, alone or with `on`, `off` or an end | Temperance's `/KeepAwake` on `co.goodinput.Temperance` (its `docs/PANELS.md`) |

**Times.** An end is a length (`1h`, `for 20 minutes`, `for half an hour`) or a
time (`until 3`, `until 9am`, `until noon`). Without one, Do not disturb lasts
until you turn it off and Keep awake until you sign out. A reminder's time comes
from the start or end of the words:

| You type | The reminder is set for |
| --- | --- |
| No time | The next morning at `quickReminderTime`, 9:00 by default |
| A day, such as `on friday` | That day at `quickReminderTime` |
| A morning, afternoon or evening | 9 AM, 3 PM or 7 PM |
| "today", or a part of the day that has passed | 7 PM if that's more than an hour away, otherwise an hour from now |
| A clock time, such as `at 3` or `at 17:45` | The next time the clock shows it. An hour from 1 to 6 with no AM or PM means the afternoon |
| A span, such as `in 20 minutes` or `in 2 days` | That much later |

A day's name in the middle of the words stays part of them.

**Nothing happens until you press Enter or tap.** The row holds the highlight as
soon as it shows. `Down` moves to the first result, and `Up` comes back. It's
offered only on the first screen.

**A reminder or note** opens on Gooseberry's card for you to check
(`RemindOnCard` or `OpenOnCard`), and Search closes once the card has it.

- The card's way back opens Search with the words you typed.
- `Tab`, or Tab change, shows other times: the one you typed, the coming evening
  and the next morning. `Tab` or `Right` moves on, `Shift+Tab` or `Left` back,
  and `Esc` closes them.
- A Gooseberry without `RemindOnCard` gets the words as you typed them, and
  offers the reminder on the note.
- If the card can't take the note, Search stays open and the row says so.

**A switch** changes in Search, and nothing opens. The row says what Enter will
do, such as "Turn on Do not disturb until 3:00 PM".

- With no `on`, `off` or end, Do not disturb and Keep awake switch the other way.
- Afterward the row says what changed, with Undo. Undo or `Ctrl+Z` puts back the
  earlier state, including an earlier end time. Enter closes Search.
- If the switch is already that way, the row says "Nothing to change".
- If it can't be changed, the row says so.

## Size, position and motion

Spacing follows Kadunce's `docs/ITASCA-VISUAL-LANGUAGE.md`. `qml/Launcher.qml`
works out the sheet's size.

| Measurement | Value |
| --- | --- |
| Width, floating | 840 px on every display, less on a small one |
| Largest height, floating | 704 px, which holds Recent apps and Recent files |
| Space between the sheet's edge and its contents | 24 px |
| Field | 44 px tall, 16 px below the modes |
| Search glyph, and the words after it | 16 px in from the field's edge, then 12 px |
| Highest the sheet's top can be | 95 px below the top of the free area, just under a maximized window's title bar, toolbar and tabs |
| Closest the sheet comes to the bottom of the free area | 10 px |
| Least of Search that always shows: the modes, the field and a little more | 160 px |
| The same with a mode open | 340 px. Files needs its folder row and one whole row of tiles, if that's more |
| Gap above the on-screen keys | 24 px |
| Resting height with `compactWhenFull` | 416 px, or more to finish the last section that started |
| Quick action row | 64 px tall, 10 px corners, 32 px icon and pill, words at 17 and 13 px |

**Height:**

- **The first screen** is as tall as its sections need. With none, only the
  modes and the field show. If the sections need more than the largest height,
  they scroll.
- **Typing, Apps, Files and Notes** use the largest height. Ask and People take
  what they need, up to that.
- **Content that doesn't fit** scrolls under a fade.
- Floating, the row of Favorites starts and ends where Recent apps' icons do.
- Floating, Favorites, Shelves and Recent files use only the rows they fill. An
  opened shelf keeps the room Shelves had. In Spread, Shelves and Recent files
  always keep two rows.

**Position.** Search sits where its largest height would be centered, within the
limits above. The field never moves: only the lower edge does. The space below
the sheet is never less than the space above it.

**With the on-screen keys up:**

- Search stays where it is, and its lower edge stops above the keys. Shuffle's
  dock hiding for the keys doesn't move it either.
- The first screen shows only whole sections. Search picks them once, for where
  the keys will stop, and changes size in one motion with them.
- Search moves up only if it would show less than the table allows, or less than
  its first section whole, and by no more than it needs. If even that doesn't
  fit, only the field shows.

**In Spread,** Kadunce gives Search its place. Search never moves up for the
keys, and shows the field alone if no whole section fits.

**Motion:**

- Search opens at its resting size. The whole sheet fades in and rises the last
  12 px over 120 ms. Nothing inside it moves separately.
- When it grows, shrinks or expands, only the sheet's edge moves. The contents
  are laid out once, at the final size.
- Apps, Files and Notes fade in where they are.

## Settings

These are the widget's settings (`applet/main.xml`). The launcher starts with
them. After a change, the next request replaces a hidden launcher.

| Setting | Default | What it does |
| --- | --- | --- |
| `recentApps`, `recentFiles` | on | Shows that section. An older `offerRecent`, off, turns off both |
| `savedFavorites`, `savedShelves` | on | Shows that section |
| `sectionOrder` | `apps,favorites,shelves,files` | Orders the sections |
| `compactWhenFull` | off | Rests at the compact height when the sections need more than the largest |
| `modeOrder` | `apps,files,notes,people,helpers` | Orders the modes after the dot |
| `showFilesPill` | on | Shows Files. Files still answer a search |
| `offerNotes` | on | Offers Notes. Off, Search never asks for a note |
| `showNotesPill` | on | Shows Notes in Search and on the dot's slide. Off, notes still answer a search |
| `notesInResults` | on | Lists notes among the results. Off, the Notes mode and the quick note stay |
| `showHelpersPill` | on | Shows Helpers in Search and on the dot's slide |
| `showPeoplePill` | off | Shows People |
| `quickActions` | on | Offers quick actions |
| `quickActionsPlace` | `above` | `among` leaves the highlight and Enter with the first result. `Up` reaches the action. With no results, the action has the highlight |
| `quickSwitchesOpenPage` | off | A switch's row opens its settings page instead: Shuffle Settings where it's installed, otherwise System Settings |
| `quickReminderTime` | `09:00` | The time for a reminder that names none. A part of the day, such as "this evening", keeps its hour |
| `quickActionReminder`, `quickActionNote`, `quickActionKeepAwake`, `quickActionDoNotDisturb`, `quickActionBluetooth` | on | Offers that action. Off, its phrases are ordinary searches |
