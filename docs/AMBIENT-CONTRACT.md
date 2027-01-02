# How the islands work

Ambient shows what's happening now, such as music and downloads, as islands
beside the dot in the panel. This page says when an island shows, what it can
do, and how the islands share the panel. For the taps, clicks and keys, see
[INPUT.md](INPUT.md).

- [Words used here](#words-used-here)
- [Which islands there are](#which-islands-there-are)
- [When an island shows](#when-an-island-shows) and [how long it
  stays](#how-long-an-island-stays)
- [Each island](#each-island): [music](#music), [Plasma's
  transfers](#plasmas-transfers), [Tettegouche's copies](#tettegouches-copies-and-moves),
  [incoming files](#incoming-files), [ends](#ends), [drives](#drives), [shared
  screen](#shared-screen), [waiting applications](#waiting-applications),
  [Core](#core), [moved windows](#moved-windows), [quick note](#quick-note),
  [Layouts](#layouts), [Show desktop](#show-desktop), [terminals](#terminals)
- [Sharing the panel](#sharing-the-panel)
- [The open card](#the-open-card)
- [Settings](#settings)
- [Host settings](#host-settings)
- [Rules for changes](#rules-for-changes)

## Words used here

| Word | Meaning |
| --- | --- |
| Island | One kind of activity, shown as a pill in the panel |
| Band | The strip of panel the islands sit in |
| Door | An island that stays without activity and opens something: the quick note, Layouts, a new terminal and Show desktop |
| End | The note that takes a transfer's place for a minute after it finishes |
| Host | A desktop, such as Shuffle, that places the widget and sets [its layout](#host-settings) |

Temperance, the status bar, handles notifications and passing events. They
don't appear in Ambient.

## Which islands there are

| Island | Shows | Comes from | Needs |
| --- | --- | --- | --- |
| Music | What's playing, or paused a short time ago | Media players, over MPRIS | |
| Transfer | Copies, moves and downloads under way | Plasma's jobs, Tettegouche's launcher, and new files in Downloads | |
| End | A transfer that failed or brought a new file | The same | |
| Drive | A drive plugged in and not opened yet | Solid and UDisks2 | |
| Shared screen | Who receives your screen | Plasma's portal | |
| Waiting application | An application that needs you | Plasma's window list | |
| Core | A fact that needs attention, such as a filling drive | Split Rock's Core, which watches the computer | Split Rock |
| Moved windows | Windows a saved layout brought from other workspaces | Kadunce, the card workspace | Kadunce |
| Quick note | A button for a new note, and your pinned note | Gooseberry, the notes app | Gooseberry, with its Capture action |
| Layouts | A button for saved layouts | Split Rock's Core | Split Rock |
| Show desktop | A button that shows the desktop | KWin | KWin on the session bus |
| New terminal | A button that opens your terminal over your work. Off at first | Your terminal application | Kadunce |
| Terminal | The terminals you put away | Kadunce, which holds their windows | Kadunce |

Without what it needs, an island isn't there, and nothing else changes.

**After a Plasma update,** waiting applications and Plasma's jobs stay off until
you rebuild Tettegouche, and the log says so. They use Plasma's own libraries,
which change between releases. If Plasma or the build names no version, it counts
as a match.

## When an island shows

An island shows only while all of these are true:

- Something is happening now that's worth keeping in view.
- Ambient knows which program it comes from.
- That program supports the actions the island offers.

Doors are the exception: they stay while their program is there and their
setting is on. System status, ordinary notifications and past activity never
show. The program doing the work keeps control of it. Ambient passes your
actions to it and keeps no history.

**While you slide from the dot,** the islands fade and an open one closes, to
make room for Search's modes. They come back when you let go
([INPUT.md](INPUT.md) § The dot).

## How long an island stays

| Activity | Stays |
| --- | --- |
| Playing media | Shows after three seconds of unbroken playing, so a video that starts by accident never shows. Stays while the player does |
| Paused media | Three minutes, then until it plays again. A phone's media, through KDE Connect, too |
| A transfer | Until it stops. If its program disappears, it counts as failed |
| An end, a drive, moved windows, a layout's missing applications | One minute |
| Waiting application, shared screen | As long as it's true |

**Never show success that wasn't reported:**

- Show progress, sizes, time left, completion and buttons only when the source
  gives them. Unknown progress stays unknown.
- A program that disappears, a file that goes quiet, or a canceled job is never
  shown as finished.
- If a program reports its progress, use that rather than what's on disk. Treat
  the two as one download only when both name exactly the same file. Never guess
  from the end of a name.
- When a source is replaced, its generation number changes. An action meant for
  the old one is refused.

**Setting an island aside** never stops or changes what it shows:

| Set aside | Until |
| --- | --- |
| Music | It starts playing again |
| A transfer | It ends. The end then skips its minute and becomes a notification |
| An end | It becomes a notification at once |
| A door | Doors can't be set aside |

While you drag or flick an island, it stays inside Ambient's part of the panel.

## Each island

### Music

Ambient reads the players once, then follows their changes. Anything a player
doesn't give stays empty.

**Which players count.** A web page's short video isn't media Ambient shows. It's
left out when all of these are true:

- Its track is a web address, with no artist, album or art.
- It's under three minutes long. A length not known yet doesn't count as short.
- Its address doesn't name a page made for watching: watch, video, play, player,
  episode, movie or live. On those pages the length isn't read, because Netflix
  reports 30 seconds for an episode.

If one process has two players, and only one names its desktop entry, the other
is left out. Spotify does this: the second is its built-in Chromium. Players that
all name nothing, such as browser tabs, all stay.

**What's shown:**

- **Artwork** comes from a local file, the web, or an image inside the track
  (`data:image/…`), as Elisa sends it. Otherwise the player's icon shows.
- **The icon** is found by the desktop entry the player names, an application id
  ending in that name (as Flatpak's do), the window class, or the player's name.
  Otherwise it's a generic player.
- **The position** moves with the player's position and rate, and stops on pause.

**Actions.** A button shows only while the player supports it, and Ambient
checks the player is still there first. A jump names the track where it can, so a
late one can't move the next track, and stays within the track's length.

**Show** needs the player's permission to come forward. Ambient asks the player
to raise what's playing, which picks a browser's tab. It then activates the
window through Plasma's window list, because KWin refuses a browser that asks
for focus. If the player has several windows, Ambient picks the one that asks
for attention or whose title names what plays. If none does within a second, it
picks none.

### Plasma's transfers

Ambient shares Plasma's list of jobs in the same process.

- If Plasma's Notifications widget holds the job service, Ambient only reads it.
  If nothing does, Ambient holds it, so transfers still report, and closes each
  job after it ends.
- Running and paused jobs show only what the list gives. Zero percent with no
  total counts as unknown.
- A job's file is its destination, if that's a file. A folder counts only if one
  of the job's description values names a file directly inside it, as KDE
  Connect's do. Description labels are never read.
- Ambient never looks at a destination on a network or user-space mount. The
  server can go away, and the panel would freeze.

### Tettegouche's copies and moves

`FileBrowser` and KIO do the work. The launcher sends the list over D-Bus each
time a row changes ([ARCHITECTURE.md](ARCHITECTURE.md) § Commands and D-Bus). It
accepts Cancel, Pause and Resume, by the job's UUID.

- The widget checks the generation number before it sends an action.
- A failed copy stays in the list for ten seconds, so the widget can report it
  once as an end. A launcher that's about to quit waits one second after a
  failure.
- A hidden launcher keeps running until its copies finish.

### Incoming files

Ambient watches the Downloads folder with inotify, for files that arrive without
a job.

- The size shown is how much has arrived so far. It isn't progress.
- A row leaves after the file goes quiet, and is shown as finished only as below.
- One is a browser renaming its partial file to a whole name.
  Browsers do that only once the file is whole, so that rename is the browser's
  own report of the end, and the row becomes an end. The name needn't be the
  one first promised: Chromium starts as `Unconfirmed 123.crdownload` and, when
  the file is done before the person has named it, goes straight to that name.
- A whole file moved in from outside the folder has arrived too. Some apps,
  such as the Claude app, save elsewhere and move the file in at the end, so
  Downloads never sees it coming. A file renamed inside the folder is no
  arrival, nor is a hidden file. Neither are files moved in together, within
  moments of each other, or while a copy or move into Downloads runs: those
  are the person's own move.
- A new file written straight under its own name, as a copy from another
  disk, has arrived once its writer has closed it, it has stayed unchanged for
  the quiet time, and three more seconds have shown it came alone. Never a
  file that was there before and is saved again in place (written over, put
  in place by a rename, or written anew after the old one moved aside), a
  file already told of (a log written again ends once), a file still held
  open, an empty or hidden one, or one of several new files within ten
  seconds, as an archive unpacked or a command writing many files.
- Files already there when the widget starts don't show.
- Only ordinary files directly in the local folder count. Writes through mmap,
  and changes made on another computer, may be missed.
- If the watch overflows or breaks, Ambient clears what it isn't sure of and
  starts watching again.
- Never add subfolders, reading from browsers or notifications, or polling.

**One download, one island.** Browsers write to a temporary file and rename it
at the end, so the row uses the final name.

| Browser's file | Handled as |
| --- | --- |
| `name.part`, `name.crdownload`, `name.partial` | `name` |
| Firefox's `stem.f3IZq8Lx.iso.part`, with eight added characters | `stem.iso` |
| Firefox's empty `stem.iso` beside it | The same row, not a second one |
| A desktop job for the same final file, as Plasma's browser integration sends | The same island. They match by the job's destination, or by the path on its Destination line |

### Ends

When a transfer stops, Ambient decides whether to say so:

| How it stopped | What shows |
| --- | --- |
| A new file arrived in Downloads | An end, with Show in Files |
| A browser renamed its partial file in Downloads to a whole name, with no job | The same end, in the download's place |
| A whole file was moved into Downloads from another folder, with no job | The same end |
| It failed | An end. A copy in Files that skipped files it couldn't read is called incomplete |
| You canceled it, or it wrote somewhere else | Nothing. You started it and saw it run |
| A new file written straight into Downloads, alone, closed and left alone, with no job | The same end, in the download's place |
| Any other file went quiet, with no job | Nothing |

The end takes the transfer's place for a minute, then becomes a notification
(`transfer.complete` or `transfer.error`). The notification history keeps it and
Temperance doesn't announce it. If you use the end, that happens at once.

### Drives

A drive shows for a minute when you plug it in and nothing opens it. A memory
card put in a reader does too.

- **It counts if** Files lists it and it's removable or can be unplugged. Drives
  there at startup, built-in drives and phones never show. Neither does one that
  you or the system mounts.
- **A tap** asks Files to open it, mounting it first, and the island leaves.
- **Ignored or set aside,** it becomes a notification (`device.added`) with Open
  in Files. Temperance doesn't announce it. Unplugging the drive closes both.

**A drive with nothing on it** has no partition table, partition, file system,
encryption or volume group. UDisks2 tells Ambient. The island shows its maker and
model, and offers Format instead of Open. Format opens Shuffle Settings at its
drives, or KDE Partition Manager, or GNOME Disks, whichever it finds first.
**The island never formats a drive.** Choosing a file system and erasing always
happen in a window.

### Shared screen

While your screen is shared or recorded, the island shows a red dot, who
receives it, and Stop. It follows the portal's status item through the
StatusNotifierWatcher. Stop presses the item's End, and a tap elsewhere does
nothing.

If notifications are quiet (the `Inhibited` property of the notification
service), a crossed-out bell and "Notifications quiet" show too. Plasma's "Do not
disturb while sharing the screen" causes this, and so does your Do Not Disturb.

### Waiting applications

An application is waiting when one of its windows sets Plasma's attention flag.
Kadunce sets it for an application whose dialog waits behind other work, and an
application can set it too. The list doesn't say which, so both show.

- The island shows the application's icon, its name and its question. The
  question is the title of its dialog, if exactly one of its windows is hidden
  from the task bar. Otherwise it reads "Waiting for you".
- A tap asks Plasma to bring the window and its dialog forward.
- If several are waiting, the newest shows.
- Moving or restacking a window is ignored.

### Core

Split Rock's Core decides when a fact needs attention, such as a drive that's
nearly full or filling fast. Ambient shows a fact only while Core asks for the
island.

Ambient reads the facts when Core appears, which can start Core, then follows
`FactChanged`. It uses no timer, and ignores a Core with another interface
version. Core keeps the fact and its history.

| Part | Example |
| --- | --- |
| What it is and how it stands | "Storage · 91% full" |
| Details and what you can do | "45 GB free · Free up space" |
| Don't tell me again | Only for a Windows program in Downloads. Core then never mentions Windows programs again |

- **A tap** asks Core to open the card that deals with it.
- **Setting it aside** tells Core, which stays quiet until it gets worse.

**A fact that asks a question,** such as bringing back your last session's
applications, opens as a card on its answers. The buttons are the fact's main
action, then Core's `choices`, then Not now (or Core's `dismissText`). Ambient
shows Core's words as given and sends back the answer you choose, with Not now as
`not-now`. It never sends an action the fact doesn't list. A fact asks if Core
gives it choices or `dismissText`. Bringing back applications and offering an
automation always ask.

**When a layout opens without some of its applications,** the island says so
once: "Mail didn't open", then "The rest of Coding is in place". A tap opens the
Layouts island. Core isn't told.

### Moved windows

Some applications can have only one window. If a saved layout needs one that's
open on another workspace, Kadunce brings it over and can put it back
(Kadunce's `docs/REQUESTS.md` § Brought over).

- The island says "Moved 3 windows here", or "Moved Claude here" for one with a
  short name, then "For the Work layout". A long layout name is shortened.
- **Put back** returns them (`putBackBroughtOver`) and leaves the layout open. A
  tap elsewhere does nothing.
- It lasts a minute, or until you put them back or set it aside, or none is left.
- If the island is folded into the bubble, pointing at it shows the message. A
  tap opens Layouts, where the message and Put back stay at the top while they
  still work.

Ambient reads the count (`layoutBroughtOver`) when Kadunce sends
`layoutBroughtOverChanged`. The layout's name comes with Core's `LayoutOpened`.

### Quick note

The quick note's island is one row of buttons, with your pinned note after them:

| Part, in order | What a tap does |
| --- | --- |
| Layouts and Show desktop, in `doorOrder` | See [Layouts](#layouts) and [Show desktop](#show-desktop) |
| **+** | Opens or closes Gooseberry's card, on a new note |
| The window's notes: a dot with a count | Shows or hides the notes stuck to the window in use |
| The pinned note: a dot of its color and its first words | Opens that note on Gooseberry's card |

**The +** calls Gooseberry's `ToggleCard`. If Gooseberry isn't running, or is too
old for that call, it runs the Capture action. Search's Notes opens only where
Gooseberry can't take the note.

**The pinned note.** Ambient asks for it (`Pinned`) when Gooseberry appears, then
follows `PinnedChanged`. It never starts Gooseberry for this. A tap calls
`OpenNote`, and starts a new note if that one is gone. The + shows without a
pinned note if Gooseberry isn't running, has no `Pinned`, or uses another
interface version.

**The window's notes** show while the window in use has notes that aren't tucked
away.

- The dot is the top note's color, 18 px, in a target up to 44 px. It has a count
  if there are several, "9+" past nine, and a ring while the notes are up.
- A tap brings the notes up open (`Show`), or puts them away (`Toggle`).
- The window in use is the one Plasma marks active. While the panel or the notes
  have the keyboard, it stays the last one.
- This uses Gooseberry's stuck-notes interface, version 1 (Gooseberry's
  `docs/DESKTOP.md` § Stuck notes on the bus). While the island shows, the widget
  says so with `DrawFolded`, and folded notes leave no dot over their window.
  With the island off, they do.

The island comes first in the group and can't be set aside. It gets extra room
after every activity: the pinned note is the first part to go, then the window's
notes. The buttons always stay.

### Layouts

A layout is a saved set of open applications. Split Rock's Core keeps them, and
the island reads them (`Layouts()`) and asks Core for every change.

**In the panel** it's a button with a panels glyph and no name. It's part of the
quick note's island if that's there, and a separate island if not. It shows
while Split Rock's Core keeps layouts, even with none saved yet.

**The island opens** from its button, from Search, or from the dock's sheet for a
pinned layout (`layoutsRequested`). On request, it opens once, on the first
widget to hear on that display, even if its islands are hidden. It then grows
from the dot. It stands 8 px above the band and never leaves the display. Kadunce
never treats it as a card, so it can't become part of a layout.

**The list** is titled "Layouts · 2 saved", and scrolls when it's long.

| Part of a row | What it shows or does |
| --- | --- |
| Picture, 56 by 40 px | Each display with its windows and their icons. A display with none in view shows a column for each group, up to four |
| Name and applications | "Zen Browser · Stack of Mail, Ghostty · Claude" |
| Open | Opens it (`OpenLayout`) and closes the island |
| Tap the row | Shows Remove (`RemoveLayout`), and Pin to dock or Unpin from dock if Shuffle's dock is there |

A row is at least 56 px tall and its buttons 32 px. Below the list are Save
what's open and Close. Pinning uses the Bottom Surface's `pinLayout`,
`unpinLayout` and `pinnedLayouts`.

**Save what's open** turns the island into a form: "Save this layout · what's
open on Work". It has a name field, a row for each open group
(`CurrentLayout()`) with Remove, then Save and Not now.

- Save needs a name and at least one group (`SaveLayout`).
- A name you've used before replaces that layout.
- Open, Save, Not now, Close, `Esc` and a tap outside all close the island.

**No layout opens when you sign in.** Plasma's session restore brings your
applications back.

**Displays.** A layout that uses a display you haven't connected is left out
until you connect it. A layout saved before layouts recorded displays always
shows. If none can open, or none is saved, the island says why the list is empty
and offers Save what's open.

### Show desktop

A button that shows the desktop and brings the windows back, like Plasma's Peek
at Desktop. It reads `showingDesktop` and calls `showDesktop` on KWin's
`org.kde.KWin` interface at `/KWin` (`ShowDesktopProvider`).

It's part of the quick note's island if that's there. Otherwise it stands beside
Layouts, in `doorOrder`. The button is lit while the desktop shows. If a window
comes forward, KWin ends it and the button goes dark.

### Terminals

A terminal is your own application: KDE's chosen terminal, or Ghostty or Konsole
if none is chosen. Kadunce holds its window over the cards
(`org.kde.KWin` at `/Kadunce/Held`), and `TerminalProvider` starts it and says
where it goes. Tettegouche never reads what's in it.

- **The button only opens a new one.** One shows at a time. Opening another puts
  the last one away.
- **Put away, they're one island,** for all of them, with the one you used last in
  front. It shows the application's picture, the command that's running or just
  finished, or else the folder, and how it stands: Running, Finished, Terminal, or
  the workspace it was left on. × ends it.
- **Where the island stands.** In the room beside the corner's buttons if a short
  name fits there, or else with the islands that come and go. The terminal opens on
  the side its island is on.
- **Its own controls** are a clear window Kadunce keeps just above the terminal
  (`TerminalControls.qml`): the lock, minimize, and a line at the foot with every
  open terminal. Only those take a press.
- **Ending asks only while something runs at that moment.** A finished command
  never makes it ask. An open editor counts as running.
- **If the terminal fails,** a message says so where it was. Closing it, or typing
  `exit`, says nothing.
- **If the panel restarts,** the terminals stay and their island comes back. If you
  remove the last Tettegouche widget, they become ordinary windows.

## Sharing the panel

**Order.** The doors come first: the quick note, then Layouts, the terminal button
and Show desktop in `doorOrder`. Everything else follows in the order it arrived. An end takes its
transfer's place.

**Width.** On an ordinary panel, the widget is as wide as the dot and its
islands, and whatever is next on the panel follows straight after. With nothing
to show, it's the dot alone. An arriving island makes its room before it shows,
and a leaving one closes it afterward. A vertical panel shows only the dot.

**When there isn't enough room** (`applet/IslandRoom.js`):

1. Every island keeps its first part, from the table below.
2. The islands then take turns adding one part each, and stop at the first that
   doesn't fit.
3. Names wait until every island has the rest, so they're the first to go. A
   song's title and artist aren't names. An island that stopped still gets a
   name it ranks before the part it stopped at, as an end ranks its name before
   what happened.
4. A finished file's name that doesn't fit whole is shortened in its middle to
   the room that's left, so its start and its ending still show. Too little
   room for even a short name, and it's left out.
5. An island without room for its first part folds into a round bubble at the
   end, which counts what it holds.

As the room changes, islands and their parts resize together, with no overshoot.
The newest island goes first for 2.4 seconds. After that the order is: waiting
application, shared screen, drive, end, transfer, music, moved windows, Core,
terminal, quick note, Layouts, new terminal, Show desktop.

| Island | Its parts, the last to go first |
| --- | --- |
| Music | Play or pause, title with artist, art, previous and next, time, length, player, the rest of a long title or artist |
| Transfer | Progress ring with the percentage, size, Cancel, then the name and source |
| End | How it ended, Show in Files, what happened, then the name |
| Drive | Icon, size, Open or Format, then the name |
| Shared screen | Stop, red dot, the quiet bell, then who receives it |
| Waiting application | Icon, name, question |
| Core | Icon, what it is and how it stands, Don't tell me again, details |
| Moved windows | Put back with what was moved, the Layouts glyph, which layout |
| Quick note | The + with the Layouts and Show desktop buttons, the window's notes, the pinned note |
| Terminal | Icon, its name, ×, how it stands |
| Layouts, New terminal, Show desktop | One button |

**Inside an island** the order is what it is, its words, then its buttons. Music
keeps its buttons in the middle, with art and title before them and the time and
player after.

- Music shows one player: the last to start, or the one you pick in the open
  card. Several transfers, or several ends, show a count.
- Hold the music island and turn the mouse wheel to size it, one part a notch.
  The widget's `musicSize` keeps the size, by its last part. Unset, it uses the
  room there is. The other islands take what it leaves.

| Measurement | Value |
| --- | --- |
| Island height | 44 px in a 64 px band, 8 px less than the panel on a shorter one, never under 24 px |
| A button's target | The island's full height, and 44 px across where the panel allows |
| Room a button takes in a row of them | Its disc and 8 px |

**Colors.** Islands are clear, with the Plasma style's text color. While the
panel asks for a solid background, as Shuffle's does when it's black, they use
the style's background, `#141414` on a dark style.

## The open card

A tap away from an island's buttons opens it where it stands, in a clear window
over the whole display. The card uses the style's background, black on a dark
style. `Esc` or a tap outside closes it back into the panel.

Every card has the same layout:

1. A title line: a picture, the name in 15 px demibold, and what it holds, such
   as "Music · Spotify" or "Layouts · 5 saved"
2. What the island is about
3. One row of buttons, with the main one filled and first, and a way out: Close,
   or Not now for Core and the layout form

| Card | What it has |
| --- | --- |
| Music | Art, position, previous, play or pause, next, the other players, and Show if the player can come forward |
| Transfers | Each transfer and end with its progress, and Pause or Resume, Cancel and Show in Files where the source supports them |
| Core's question | Its details and answers |
| [Layouts](#layouts) | The list, or the form |
| Quick actions, opened from Search | Each action with an example and Try ([SEARCH-CONTRACT.md](SEARCH-CONTRACT.md) § Helpers) |

If you ask for a card while another is still opening or closing, the new one
takes its place.

## Settings

| Setting | Default | What it does |
| --- | --- | --- |
| `showAmbient`, "Show islands beside the launcher" | on | Off, only the dot shows |
| `showQuickNote`, "Show the quick note island" | on | Off, folded notes show their dot over the window again |
| `showLayoutsIsland`, "Show the Layouts island" | on | Shows the Layouts button |
| `showDesktopIsland`, "Show the Show desktop island" | on | Shows the Show desktop button |
| `showTerminalIsland`, "Show the button that opens a terminal" | off | Shows the button for a new terminal |
| `doorOrder` | `layouts,desktop` | Orders those buttons, named `layouts`, `terminal` and `desktop`. One it leaves out comes first. Those of the quick note always follow |
| `musicSize` | unset | The last part of the music island to show: `toggle`, `title`, `art`, `skip`, `time`, `duration`, `player` or `whole` |

### Host settings

A host uses these to place the widget around something else, such as a centered
dock with a widget on each side. They aren't on the settings page, and their
defaults suit an ordinary panel.

| Setting | Values | Default |
| --- | --- | --- |
| `launcherPlacement` | `start`, the dot before the islands; `end`, after them; `none`, islands with no dot | `start` |
| `ambientShows` | `all`; `media`, music alone; `others`, everything but music; `live`, music and what comes and goes, with the pinned note and the window's notes; `doors`, Show desktop, Layouts, the terminal button and the + in the screen's corner | `all` |
| `ambientAlign` | `center`, `start` or `end` of the room the islands have | unset: beside the dot, with the widget as wide as its islands |
| `islandOutline` | on, each island is a faint pill; off, words and glyphs alone | on |
| `islandSpacing` | Room between islands, 4 to 32 px. A value outside that uses the nearest end. Without an outline, it's also the room at the end the group sits against | unset: 8 px with an outline, 24 px without |
| `pearlLook` | `pearl`, the dot; `magnifier`, a search glyph of the same color, size and place, with a thin ring round it while Search is open | `pearl` |

**Placement:**

- With `ambientAlign` set, Ambient measures from the dot to the next visible
  widget on its right in the same panel, ignoring spacers. If there's none, it
  keeps only each island's first part. It never pushes a centered dock off
  center.
- A host with a row of its own beside the widget may seat the dot and Voice's
  microphone in it: it sets `dotPlace` and `voicePlace` on the widget's item to a
  place it draws, and to null to give them back. The islands, the doors and what
  Voice says stay in the widget. `hasVoice` says whether the microphone shows.
- With the dot at the `end`, sliding to Search's modes runs to the left.
- A widget with no dot has no shortcut, takes no keyboard focus, and ignores
  Plasma's launcher key. Its islands still open.
- When the panel asks for a solid background, islands use it whatever
  `islandOutline` says.

**Two widgets on one panel** never show the same island twice. If their settings
overlap, the widget added first keeps it. Widgets on different panels share
nothing. There are two ways to split the islands:

- `media` on one side and `others` on the other.
- `live` on one side and `doors` on the other.

**`live` at the `end`** puts music nearest that end. Each new arrival goes beyond
it, then the pinned note, then the bubble. Nothing already there moves.

**`doors`** draws no islands but the terminals' (`CornerDoors.qml`). A chevron at
the screen's edge slides out the buttons: Show desktop in the corner, then Layouts,
then the terminal button, then the +. `doorOrder` reads toward the corner and orders
all but the +, and settings can turn each off. `doorsOut` keeps
them out. A second chevron, beside the last button, changes that setting. It
needs 34 px of the band beyond `Layout.minimumWidth`, and isn't there without
them. A card grows from its button. The host can tell this widget by its `standsInCorner` property.
It must give it the band as far as the screen's edge, and at least
`Layout.minimumWidth`.

**Without an outline,** only space separates the islands:

| Measurement | Value |
| --- | --- |
| Room between islands, and at the end the group sits against | 24 px, or `islandSpacing`. A centered group has none at its ends |
| Album art | 40 px in a 64 px band, with corners of 0.15 of its side. It matches an application's art in Shuffle's dock: 42/48 of an icon square that is 5/7 of the band's height |
| Icon of a waiting application or drive | The whole icon square |
| Room between a picture and its words | 8 px |

With an outline, art is 68% of the island's height with 10 px corners, and icons
are 24 px. Both are a little smaller on a short panel.

## Rules for changes

- Touch, mouse and keyboard must reach the same actions.
- An island acts only on its source, and never shows an action the source
  doesn't support.
- Closing a card returns it to the panel. It never opens Search.
- With no activity, only the doors show.
- **Never add** a daemon, a polling loop, saved history, another task manager,
  progress guessed from notifications, or an activity list shared with other
  applications.
