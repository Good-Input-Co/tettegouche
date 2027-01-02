# Changelog

What changed for a person using Tettegouche, newest first. Commits have the
technical detail. Kadunce shows windows as cards, and Spread is its view of all of
them. Gooseberry is the notes app. Split Rock looks after the computer.

## 1.2 and later, from December 24, 2026

Versions 1.2.0 to 1.2.2, and anything added since the last of them.

**Choosing and saving files for an application**

- The window is narrower and has one size on every display, whatever the folder
  holds. It opens over the application that asked, even with two displays. If it
  would nearly cover that application, it opens in the middle of the screen.
- A long application name or file type no longer pushes Cancel and Open out of
  view.
- Long names run onto a second line and keep their endings, so you can tell similar
  ones apart.
- You can choose the format beside Cancel and Save. The name gets that format's
  ending unless you type your own. Before, the first format was always used.
- Typing the same ending again no longer saves "note.txt.txt".
- Saving always starts with the name the application asked for, and uses the name
  you type. The second time you saved, typing used to go into the search field.
- Typing a folder's name opens that folder. Files says so if a folder can't be
  saved in.
- If you pull out the drive you're saving to, Files tells you before you can save
  anything else, and keeps the name you typed.
- A click beside the window no longer cancels while you're saving or have several
  files chosen.
- Delete and F2 no longer move or rename files here.
- Choosing a folder where there are only files now says "No folders here". "All
  files" includes names with no ending, such as "Makefile".
- Choosing several files for one application no longer affects the next one, where
  folders got a tick instead of opening.

**Files**

- You can undo a move, copy, rename, new folder, new file or a move to Trash, with
  Ctrl+Z or Undo in the menus. Undo never replaces or deletes anything newer, and a
  copy it takes back goes to Trash.
- Dragging files onto a folder, a place or a drive asks whether to move, copy or
  link them. Hold Shift to move or Ctrl to copy without being asked. Files also
  follows KDE's setting to move without asking.
- A file you replace stays until the new one has arrived whole. Then it goes to
  Trash, and Undo brings it back. If it can't go to Trash, Files asks first.
- The side bar opens with its names showing at every size, and stays folded if you
  fold it.
- You can add a folder to the side bar without leaving Files. Tap +, go to the
  folder and tap Add. A folder's menu also has Add to places.
- You can put everything in the side bar in any order. Drag it, or touch and hold
  it first. A drive keeps its spot while it's unplugged.
- A folder kept in the side bar stays there when Files moves or renames it.
- Everything in the side bar but Home can be hidden: Recent, folders, Trash,
  drives and phones. Right-click it, or touch and hold it, and choose Hide. Every
  menu in the side bar has Show or hide places…, which lists everything, hidden
  items too, so one tap on an eye brings an item back.
- A drive hidden in Dolphin now waits in Show or hide places. Before, Files left
  it out with no way to show it.
- Moving an item in Show or hide places works again. Before, the drag scrolled the
  list instead.
- Places and Drives each have a thin line with their name. Tap it to fold the group
  to that line, and again to open it, as in Dolphin. Home stays when Places is
  folded, and Files remembers each.
- The menu has Duplicate, Copy location, New text file and Open terminal here. A
  menu too long for the window scrolls.
- The scroll handle is in the margin, so it no longer covers files. The folder's
  name is no longer cut when you choose a file.
- The side bar fades at the bottom while there's more below.
- A question about a name already taken now shows even if it came while Files was
  opening. Before, the copy waited and you couldn't see why.
- Choosing thousands of files, or opening a folder on a drive that has stopped
  answering, no longer freezes Search.

**Helpers and Ask**

- Ask shows seven Helpers, and the rest are one click below. Edit lets you choose
  which show and in what order, by touch, mouse or keys. A Helper below that needs
  you is named beside the button. Typing finds them all.
- Backup, Bring your things, Check this PC, Protector and Report a problem each have
  their own icon. They all had the same wrench.

**Search and Apps**

- You can talk to Search, where the voice package is installed. Tap the microphone
  in the field, or hold Space with nothing typed. Search stops listening by itself
  when you stop talking. Everything stays on the computer.
- A microphone can stand beside the dot, for one tap from anywhere. It's off until
  you turn it on in the settings. It listens in an island of its own.
- Say "open" and an application's name, or its first word, to open it. If it's
  already open, it says so and comes forward. From the microphone beside the dot,
  Search stays closed. If no application fits, or more than one does, Search tells
  you.
- Sliding from the dot offers the same modes as Search, in the order you set. Files
  leaves both when you switch it off. Before, the slide kept its own order, and kept
  Files.
- A name that's written down as another word, such as "creator" for Krita, is still
  found.
- A time in words counts in a reminder, "do not disturb" and "keep awake": "at
  three", "at half past three", "in twenty minutes". Before, it was left out, and the
  reminder was set for the next morning.
- If a terminal, a browser or another application that offers New window is open
  only on another workspace, choosing it opens a new window here. Before, nothing
  showed up.
- Changing your icon theme changes the icons in Search, Apps and Files right away.
- Apps leaves out Split Rock's launcher entry while the Helpers mode shows, because
  both open the same thing.
- The arrow keys and Enter work in Search's menus.
- The faint words in an empty field, such as "Write it down…", are readable on every
  color scheme.
- Apps shows what was just installed or removed even when Search was in use at
  the time, where it could keep the old list until Search next started.
- Meta+N starts a quick note from anywhere and puts it away when you press it
  again. You can change the key in System Settings, under Shortcuts.
- Hold the music island and turn the mouse wheel to choose how much of it shows.
  It keeps that size.
- The music island keeps its controls in the middle and its time and player at the
  end. A long title shows whole if there's room.
- The Layouts card stands a little above the panel and names each layout's
  applications without repeating their icons.
- A saved layout in Search's results shows a small map of its windows. The map no
  longer comes out empty, or runs past the edge of a display.
- A folder in Apps is drawn as Shuffle's dock draws its folders: a badge holding
  its first four applications.
- Sliding from the launcher dot to Apps, Files, Notes or Ask opens it in a
  window of its own instead of a full-screen Search, and brings its window
  forward where it is open already. With cards, a new one stands beside the card
  in front if both fit. A tap on the dot still opens Search.
- Search opens at once when a recent file is on a network drive that has
  stopped answering. Such a file joins Recent files once its drive answers.
  Typing doesn't wait for one either, nor does the menu of a file found there.
- Show desktop, Layouts and the quick note can stand in the screen's corner,
  behind a small chevron, where the desktop is laid out for it: push the
  pointer into the corner, tap the chevron, or press it, slide and let go on
  the one you want. Music, downloads and the rest then share the other side,
  music nearest the dock.
- Those buttons can stay in the corner all the time, with no chevron at the
  edge. That's off at first. Point at them or tap, and a chevron beside them keeps
  them out or tucks them away. Sliding from the corner's own button off the screen's
  edge tucks them away too.
- People and Ask open windows of their own when you open them from a pin.

**Helpers**

- A Helper or Updates opened from Search, or a Core row in the panel, comes
  forward over the window you were using. Before, with another window open, it
  could open behind it, and only "Helpers · Waiting for you" showed on the dock.
- A settings page opened from Search, such as Voice's, comes forward too, whether
  Settings was open or not. Before, it could stay behind with "Settings · Waiting
  for you" on the dock.

**Islands**

- A download from a browser, or from an app built on Chrome,
  now stays for a minute once it's done, with its name and Show in Files, then
  waits in the bell. Before, its island left two seconds after the last write.
  So does a file an app saves elsewhere and moves into Downloads at the end, as
  the Claude app does, and a download finished before you named it.
- A file copied into Downloads from another disk, or saved straight there by
  another program, now ends the same way once it's whole. Before, it said
  Downloading and then nothing. A file saved again in place, a log written
  again, or many files at once, as an archive unpacked, still say nothing.
- A finished download shows its name even when the panel is short of room,
  shortened in the middle so its start and its ending still show. Before, the
  name was left out whenever "Arrived in Downloads" didn't fit.
- The island that says windows were moved here stays inside its own room while you
  drag it away. Before, it slid over the dot and the dock.
- The Layouts island stays while it's switched on and Split Rock is there. Before,
  it left when nothing was saved, or when every saved layout needed a display that
  wasn't connected.

**People**

- Joining two people joins the two you picked. If they shared a home or office
  number with someone, it could join that other person instead, or do nothing.
- You can join a person who has no number or address, and turn down a match
  suggested for them.

## 1.1.33 to 1.1.46, December 16 to 22, 2026

**Search and Ask**

- Search stays one width, and typing, Apps, Files and Notes all open at one size.
  The field no longer moves when you switch between them. Expand, Pop out and Close
  keep their places too.
- Search's buttons say their names when you point at them.
- Ask lists the everyday Helpers first, and has a Settings tile at the end.
- Ask's field reads "Find a Helper or Ask a question".
- Notes shows one line for each note.

**Apps and Files**

- Apps, Ask and People open in windows of their own with Pop out, as Files does.
- Apps and Files fit more rows on the screen.
- When two copies of an application are installed, each says where it came from,
  such as Flatpak. **About this app** shows its version, size and what updates it,
  and lets you uninstall one copy.
- Put in folder opens a list of folders, instead of one line for each folder.
- Files can run a program you downloaded, such as an AppImage. It asks once first.
- A folder on a drive starts its path at the drive's name.
- A drive that is unmounted or ejected leaves the list right away. Before, it
  stayed until you opened Files again.
- Files no longer lists the system's root, or a folder mounted in a second place,
  as a drive.
- The window for choosing a file opens over the application that asked, with the
  names of the places showing.
- `tettegouche --folder PATH --window` opens a folder in a Files window.

**Islands**

- A streaming site's trailers and previews no longer bring up the media island.
  Other media shows after it has played for three seconds.
- **Show** on the media island brings the browser forward at the tab that is
  playing. Before, the browser stayed behind other windows.
- A new drive with nothing on it shows an island with **Format**, which opens
  Shuffle Settings, KDE Partition Manager or GNOME Disks.
- A drive that is mounted as it arrives no longer flashes an island.

## 1.1.26 to 1.1.32, December 14 to 15, 2026

- Files can be the window an application shows to open or save a file. Shuffle
  turns this on.
- Apps, Files and Search have new icons.
- Search opens no higher than a window's tabs, so it doesn't cover them.
- With the on-screen keys up, Search shows whole sections only, never a heading
  alone.
- In Spread, one row of favorites takes only that row's height.
- Recent files' last line of text is no longer cut off.
- Icons for drives in Files are readable on a light color scheme.

## 1.1.2 to 1.1.25, November 26 to December 13, 2026

These are the first tagged versions of 1.1, with everything added since September.

**Search**

- `Meta` opens Search ready to type, with no shortcut to set up. The dot opens it
  without bringing up the on-screen keys.
- A row along the top switches between the first screen, Apps, Files, Notes and
  Helpers.
- The first screen shows recent applications and recent files in two sections. You
  can turn each one off.
- Search stays ready after you close it, so it opens faster, and it keeps its
  place when the on-screen keys come up. After an update, the new version opens the
  next time.
- The chosen result shows its actions under it, such as New Window, or Open With…,
  Show in Folder, Copy Path and Move to Trash.
- An application that is already open comes forward, with or without Kadunce.
- Documents with your words inside them are listed after files named for them.
- "time in London" answers with the time there.
- Search the web is the last line of the results. Your browser comes forward with
  the new tab.
- Windows' names for its tools work: "Task Manager" finds System Monitor, and
  "Control Panel" finds System Settings.
- Everyday search leaves out what browsers and applications keep in their
  profiles. "Search all files" still lists it.
- Search no longer lists files that have been deleted.
- You can uninstall an application from its sheet. With Split Rock, it finds the
  package and asks you first. Without it, the software center opens.
- Typing stays fast however many files match, and results no longer draw over each
  other.

**Quick actions and People**

- Type "remind me to…" or "note: …" to start a note, or "do not disturb until 3",
  "bluetooth off" or "keep awake 1h" to change that switch in Search. Undo puts a
  switch back.
- Settings turn off all quick actions, or one at a time.
- "quick actions" opens a list of them, each with a button to try it.
- People finds your contacts and hands a number or address to the application that
  texts, calls or emails. It's off until you turn it on.

**Notes, with Gooseberry installed**

- Notes in Search opens a board of every note, with folders. A note opens on
  Gooseberry's card, and **‹ Notes** comes back.
- Typing in Search finds notes too, listed after every file and folder.
- A **+** in the panel starts a quick note, and the note you pinned shows beside
  it. A dot shows when the window you're using has notes.

**Helpers and Layouts, with Split Rock installed**

- Helpers lists everything Split Rock can do, and typing narrows the list.
- Something that needs attention, such as "Storage · 91% full", shows as an island
  and in Search.
- A Windows program's island has **Don't tell me again**.
- Layouts opens window layouts you saved, from Search or from the panel. You can
  pin one to Shuffle's dock. A layout for a display that isn't connected waits out
  of sight until it is.

**Apps**

- Sort by A to Z, Most used or Newest installed. Updating an application no longer
  makes it look new.
- Drag one application onto another to make a folder, or use New folder.
- An application's sheet has its own actions, Hide, Edit Application… and
  Uninstall….
- Icons come in four sizes. The arrow keys choose an application.
- Apps shows applications as they're installed or removed, Flatpaks included.
- Apps has its own icon, which you can pin to a dock.

**Files**

- Open, copy, move, rename, compress and extract files. Copies run side by side,
  each with Pause and Cancel.
- Files asks when a name is taken: Replace, Skip, Keep both or Stop, or Merge for a
  folder.
- A copy skips a file it can't read, carries on, and says what was left behind.
- Restore puts back only the item that Files moved to Trash.
- Trash, Recent, tabs, thumbnails, Properties, and search inside folders.
- Drives and Android phones are listed under the places. You can eject drives.
- The places are shared with Dolphin, and you can add, rename, hide and move them.
- Drag files to and from other applications. They always get a copy.
- Pop out opens Files in its own window. The dock opens it that way too.
- Files can be the desktop's file manager.
- Large folders open whole and in order.
- `Meta+G` opens Apps and `Meta+E` opens Files.

**Islands**

- Each kind of activity has its own island beside the dot: media, transfers, new
  downloads, drives, a shared screen and applications waiting for you.
- The islands take only the room they need, so the task icons follow right after
  them on an ordinary panel.
- Tap an island to open its card. Flick it sideways to set it aside.
- Transfers that fail stay for a minute, then go in the notification history.
- Paused music leaves the panel after three minutes, and comes back when it plays.
- The shared screen's island says when notifications are kept quiet.
- Album art shows for files with the cover inside them.
- With two Tettegouche widgets on one panel, an island shows only once.
- A network drive that stops answering no longer freezes the panel.
- After a Plasma update, the islands for waiting applications and Plasma's own
  transfers stay away until you install Tettegouche again.

**Look, language and access**

- Press the dot and slide to open Apps, Files, Notes or Helpers directly.
- Everything follows a light or dark color scheme, and Plasma's animation speed.
- German, French, Spanish and Brazilian Portuguese. These translations are
  machine-made, and corrections are welcome.
- Screen readers read out Files, the results and the controls.
- The installer restarts the panel, so you don't need to sign out.

## September 2026

- Search on this computer, with everyday results or all files, and a list of
  folders to skip.
- Details under a setting, such as connected Bluetooth devices.
- The dot in the panel, which opens and closes Search.
- Search opens inside Kadunce's Spread when Kadunce is installed.
