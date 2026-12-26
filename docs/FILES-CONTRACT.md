# How Files works

How Files lists, opens, copies, moves and deletes files, and the rules any change
to it has to keep. What each tap and key does is in [INPUT.md](INPUT.md),
and what Files doesn't do is in [LIMITATIONS.md](LIMITATIONS.md).

- [Rules that protect people's files](#rules-that-protect-peoples-files)
- [Folders, places and tabs](#folders-places-and-tabs)
- [Choosing and opening files](#choosing-and-opening-files)
- [Answering as the file manager](#answering-as-the-file-manager)
- [Choosing for an application](#choosing-for-an-application)
- [Thumbnails and Properties](#thumbnails-and-properties)
- [Copying, moving and deleting](#copying-moving-and-deleting)
- [Files' own window](#files-own-window)
- [When Search closes during a job](#when-search-closes-during-a-job)
- [Current boundary](#current-boundary)

Kadunce shows windows as cards, and Spread is its view of all of them. Ambient is
the set of islands beside the dot in the panel. KIO is KDE's library for file
work.

## Rules that protect people's files

- Never overwrite, merge, move or permanently delete anything unless the person
  asked for it.
- Never say a job finished unless KIO, or whatever ran it, says so.
- Never pass a file name or path through a shell.
- Check the files a job will work on against the folder as it is listed now. When
  a dialog or menu acts later, check its target again.
- Never touch saved or removable paths while the launcher is starting, because a
  missing drive could hold it up.
- Test copying, moving and deleting on throwaway files. Never use a person's own
  files or Trash.

## Folders, places and tabs

`FileBrowser` does the listing, tabs, history, chosen files, focus, clipboard and
file jobs. `FilesPane.qml` draws the result.

- `KCoreDirLister` lists folders in the background. Moving to another folder
  disconnects the last lister, and a late reply can't replace a newer folder.
- A folder shows once its whole list has arrived, sorted once, so nothing moves
  after you see it. A slow one, such as a phone or a network share, shows what it
  has after half a second. After that it adds more once a second, or less often
  if adding takes long.
- A file's type comes from its name. Files reads the start of the file only if
  the name says nothing.
- Files can show four kinds of place:

  | Place | Address |
  | --- | --- |
  | A local folder | Its path |
  | Recent | `recentlyused:/` |
  | Trash | `trash:/` |
  | A search of a folder and everything inside it | `filenamesearch:` |

- An item in Recent or a search stands for a local file, and every action applies
  to that file. You can't create or paste anything in Recent, Trash or a search.
  Recent and a search are listed again each time, because KDE only watches
  folders.
- Recent is KDE's own list for the current activity, newest first. KDE's first
  answer can skip the file after one that no longer exists, so Files asks twice.
- Files tells KDE's activity service about each file and folder it opens, as
  Dolphin does, so they show in Recent here and across Plasma. Plasma's privacy
  setting decides whether they're kept.
- Search inside folders starts only when you ask. It uses KDE's file name search,
  which reads the folders and needs no file index. It matches names only, letter
  for letter. It includes hidden files only while they're shown. A search started
  from a search replaces it, so Back returns to the folder.
- The places are KDE's own list (`user-places.xbel`, read and written by
  `PlaceBook`), shared with Dolphin and every Open dialog: a place added,
  renamed, hidden or moved in Files is the same there, and the other way round.
  Recent always comes first. Only local folders and Trash are places in Files;
  network and search places are left to Dolphin. Other media mounted under
  `/run/media`, `/media` or `/mnt` are found from mount metadata, read without
  `statvfs` or readiness probing.
- Drives follow the places, built-in first: those KDE's file dialogs and Dolphin
  list, by KDE's own rule read from Solid, less any hidden in Dolphin's places.
  They follow drives coming, going, mounting and unmounting. A mounted drive's
  free space is read off the GUI thread, at most every half minute; network
  mounts are never read. Solid is first asked when Files opens, never at
  launcher startup. KDE's places model is not used:
  it answers a failed lookup of its own with a widget message box, which aborts
  the launcher.
- Solid mounts a drive when you open it.
- You can eject a plugged-in drive once it's mounted. Files unmounts it and powers
  it off if the system can, or ejects the disc. If one of Files' own jobs is using
  the drive, the eject waits for the last one to end.
- When a drive unmounts or leaves, every tab showing or searching it goes Home.
- You can open up to 20 tabs. Path, history, scroll position, order, filter and
  hidden files belong to each tab or window. The tabs' folders are saved for next
  time, including Recent and Trash. A search is saved as its folder. History and
  chosen files aren't saved.
- Typing filters by name, ignoring case, within what is shown. Enter must never
  open an application result that isn't on screen.

### Phones

Android phones are listed with the plugged-in drives:

| Connection | When it's listed | How it opens |
| --- | --- | --- |
| Cable | While the phone shares its files | Through kio-fuse, which shows KDE's address for the phone as a folder |
| KDE Connect | While it's paired, in reach and sharing its files | At its shared storage, inside the folder where KDE Connect mounts it with sshfs. That mount isn't listed a second time as a network share |

- A phone has no eject button. Unplugging it, or taking it out of reach, sends
  every tab showing it Home.
- If the phone refuses, Files says what to allow on it. If kio-fuse or sshfs is
  missing, Files names it.
- Files asks KDE Connect only while it's running, and never waits for it.

## Choosing and opening files

- Handle a touch once. The mouse events that Qt makes from a touch must never
  repeat a tap or a hold.
- The box you draw with the mouse chooses only files in the list on screen. What
  Ctrl and Shift do is worked out from the files chosen when you pressed.
- Files open through `KIO::OpenUrlJob`, in the application KDE has set for that
  type, with its prompts to run programs turned off. A URL is data, never a shell
  command.
- Open with starts the application through `KIO::ApplicationLauncherJob`. "Always
  use it" sets KDE's default for that type through `KApplicationTrader`. A file
  that no application opens offers Open with instead of an error.
- A program, such as an AppImage, runs through `KIO::CommandLauncherJob`, in its
  folder. This never includes scripts or text files. If it isn't allowed to run
  yet, as with every download, Files asks "Run “name”?" first. **Run** gives it
  permission to run and starts it.

## Answering as the file manager

Files can be KDE's file manager, but installing Tettegouche doesn't make it one.
Files takes over once both of these are done:

1. `io.github.carlsonjm.Tettegouche.Files.desktop` is KDE's default for folders.
   It accepts every KIO address, and ranks below Dolphin until then.
2. The service file for `org.freedesktop.FileManager1` is where D-Bus looks for
   services. Tettegouche installs it in `share/tettegouche`, which D-Bus doesn't
   read.

What it opens:

| Request | What happens |
| --- | --- |
| One or more local folders | The first opens in the tab shown, and each other one in a new tab |
| Recent, Trash or a plugged-in phone | Opens it, as its row in Files does |
| Show files | Opens their folder with the files chosen. Files outside the first one's folder are left out |
| Show a file's Properties | Opens its folder with Properties open for the first file |
| Anything Files doesn't browse, such as a network share | Goes to Dolphin. Files says so if Dolphin isn't installed |

- A Dolphin window that is already open holds `org.freedesktop.FileManager1`, and
  answers "Show in folder" while it runs.
- Files is listed among the applications, so Search finds it by name. It opens in
  its own window from there and from the dock.

## Choosing for an application

Files can also be the window an application shows to open or save a file.

- Every launcher answers the desktop portal's file chooser,
  `org.freedesktop.impl.portal.FileChooser`, as
  `org.freedesktop.impl.portal.desktop.tettegouche` (`src/FileChooserPortal.h`).
- The portal uses it only if the portal's settings name Tettegouche for the file
  chooser. The service and portal files are installed in `share/tettegouche`, and
  Shuffle puts them in place.
- Applications that draw their own file chooser keep it.
- A request opens Search on Files, even while Files has a window, at a size of
  its own (`pickSize` in `qml/Launcher.qml`): 680 wide and 624 tall, four files
  across beside the places' names, the same on every display and in every
  folder, trimmed only by a smaller screen. It has that size from its first
  frame, and stands centred over the window that asked, or in the room. The top
  line says what the application wants, in Search's words
  ("Open a picture", "Save a file", "Choose a folder"), and which application
  asks, in place of the modes, Expand and Pop out. Search's other screens are
  not reachable until it is answered.
- Only what the application accepts is listed, by its name patterns and types,
  with every folder; asked for a folder, only folders. The type pill changes
  which of its types is listed, and the one on is sent back.
- The folder an application names is looked for without waiting on it: one that
  is gone, or on a drive that never answers, leaves the folder shown.
- You can choose several only if the application takes several, and that ends with
  the request. Files are ticked, and folders still open.
- Double-click, Enter or a second tap sends a file to the application. A folder
  opens.
- When saving, the name is selected up to its ending. Choosing a file copies its
  name. Files asks before it replaces a file with the same name.
- You can only save into a folder. If a folder can't be written to, Files says so
  before it answers the application. Typing a folder's name opens that folder. A
  slash is never part of a name.
- A name too long for its tile goes on over a second line, in the place of its
  size, and keeps its ending. Files opened from Search keeps one line.
- Cancel, ×, Esc, Search put away any other way, and the portal's own Close
  all answer that nothing was chosen. A second request gives up the first.
  Choosing never copies, moves or opens anything itself.

## Thumbnails and Properties

- Photos, videos, PDFs and documents show KDE's thumbnail, from the cache KDE
  shares with Dolphin. Sound, text, fonts and folders keep their icons. KDE has no
  thumbnails for Word and Excel files.
- Files makes at most four thumbnails at once, and the rest wait in order. A tile
  that leaves the screen, or a change of folder, cancels its request. KDE's own
  limits on file size apply.
- Thumbnails are asked for at the display's pixel size, in KDE's steps of 128, 256
  and 512 pixels.
- Properties shows what the list already knows right away. KIO counts a folder's
  size in the background, and KDE's metadata readers read the details of photos,
  songs and videos. Closing Properties drops whatever hasn't arrived.

## Copying, moving and deleting

### Jobs, copying and dragging

- Copying, moving, making a folder, renaming, Trash, restoring and drops between
  folders are KIO jobs that run in the background, side by side. Each has an ID,
  progress, and the Pause and Cancel it supports. No other action
  waits on one.
- Copy and ordinary internal drag preserve originals. Paste honors an explicit
  KDE cut marker and then moves. A successful move clears only the unchanged,
  matching cut clipboard.
- Internal drops validate listed sources and destination, deduplicate paths, and
  reject self/descendant folder copies.
- Files carried out to another application are offered as a copy only, as the
  addresses of items still listed, and are exported to KDE's document portal so
  a sandboxed application can read them. The process stays alive until the
  other application takes or refuses them.
- A drop from another application is always a copy, whatever that application
  offers, into the folder shown or a folder in the list. Only local files and web
  addresses are accepted. A file already in that folder is left alone, and so is a
  folder dropped into itself or a folder inside it. A name already taken asks, as
  Paste does.

### Names, replacing and deleting

- Folder and rename inputs reject empty names, dot/dotdot, slash, and NUL. A
  captured target check prevents a changed selection from renaming another item.
- No job receives an overwrite flag. A name already taken asks you, one
  question at a time: Replace, Skip, Keep both under KDE's suggested name, or
  Stop, with a choice for the rest; a folder merges instead of being replaced.
  Nothing is replaced without Replace. In a copy or move of several, a file
  that cannot be read is skipped and the rest go on; the job ends saying what
  was left behind, to Files and to Ambient. Any other error, or an unreadable
  file alone, stops the job with its message; items already done stay, and
  the job says it finished only in part.
- Permanent deletion happens only in Trash, and only after a confirmation:
  Empty Trash, from the folder's menu, giving the count and size, which also
  forgets the restore records; or Delete for good on items chosen in the Trash
  place. Restore there puts the chosen items back where they came from through
  KIO's own restore.
- Compress and Extract are Ark's own batch jobs, which Plasma tracks, so Ambient
  shows them. Files starts them and owns none of their progress. It waits for
  Ark to end, and Ark goes on if Files closes first. What is new in the folder
  then is what Ark made: while the line still says Ark is working, it names
  that, or says nothing was made, and a single new item is chosen where Files
  still shows the folder.
- The line beside the row's buttons is about the last thing done. Going to another
  folder, tab or search clears it, unless a job is still running.

### Trash

- Delete and **Move to Trash** ask first. Dropping files on Trash doesn't. If
  Trash fails, Files never deletes the files for good instead.

**Restore last trashed item** covers only what Files itself moved to Trash, newest
first, one at a time:

1. For each item, Files saves its place in Trash, where it came from and when it
   went.
2. Before restoring, Files asks Trash what it holds there now. If the item is
   gone, or a different one is in its place, Files drops the record, so that the
   one before it can be restored.
3. Restoring never overwrites a file. If it fails, the record is kept.
4. A record is also dropped when its item is restored or deleted in Trash, or when
   Files reads Trash and the item isn't there. The menu offers the action only
   while there's something to bring back.

## Files' own window

- Sliding from the dot to Files opens this window, not Files in Search.
- **Pop out** opens an ordinary window in the same process, with the tabs, folder
  and view that Files in Search has, and Search closes. After that each window has
  a `FileBrowser` of its own, so Pop out again opens another window.
- Only Files in Search remembers its tabs for the next start.
- Inside Kadunce's Spread, a window opens at the size of Search's card and takes
  that card's place. Elsewhere it opens at 64% of the free width and height, and
  never under 420 × 320.
- The windows' application ID is `io.github.carlsonjm.Tettegouche.Files`. The dock
  and Plasma's window list name them Files, and Kadunce treats each one as a card.
- While a window is open, these go to the window you used last and bring it
  forward, even from minimized: `Meta+E`, sliding from the dot, a drive's island,
  and a folder or file another application asks to show. Choosing Files in Search
  still opens it in Search.
- A question about a taken name shows in the Files that started the copy.
- Ambient shows copies and moves from these windows together with Search's. A
  window closed during a copy stays hidden until the copy ends. Closed windows are
  used again for the next Pop out.

## When Search closes during a job

- Closing Search hides the launcher and gives its place in Spread back right away.
  The process doesn't end while a job is running or a Files window is open.
- If a job meets a name already taken while the launcher is closed, the launcher
  opens again on Files to ask.
- Opening Search again shows each job as it is now, including errors that arrived
  while it was closed.
- You can go to other folders while a job runs. It doesn't change where the job
  puts its files.
- If the process is killed during a job, a half-written file may be left behind.

Other programs can follow the jobs on D-Bus, at `/Activities`, interface
`io.github.carlsonjm.Tettegouche.Activities1`. It gives a numbered snapshot of the
copies and moves, with Cancel, Pause and Resume, each checked against the job's
UUID. Ambient uses it, and checks that its snapshot is current before it acts on a
job. The jobs still belong to Files.

## Current boundary

There is no content search, network location browsing, split view, or general
undo. An iPhone is not verified.
