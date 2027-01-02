# How Files works

How Files lists, opens, copies, moves and deletes files, and the rules any change
to it has to keep. What each tap and key does is in [INPUT.md](INPUT.md).

- [Rules that protect people's files](#rules-that-protect-peoples-files)
- [Folders, places and tabs](#folders-places-and-tabs)
- [Places and drives](#places-and-drives)
- [Choosing and opening files](#choosing-and-opening-files)
- [Answering as the file manager](#answering-as-the-file-manager)
- [Choosing for an application](#choosing-for-an-application)
- [Thumbnails and Properties](#thumbnails-and-properties)
- [Copying, moving and deleting](#copying-moving-and-deleting)
- [Undo](#undo)
- [Files' own window](#files-own-window)
- [When Search closes during a job](#when-search-closes-during-a-job)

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
- You can open up to 20 tabs. Path, history, scroll position, order, filter and
  hidden files belong to each tab or window. The tabs' folders are saved for next
  time, including Recent and Trash. A search is saved as its folder. History and
  chosen files aren't saved.
- Typing filters by name, ignoring case, within what is shown. Enter must never
  open an application result that isn't on screen.

## Places and drives

The places are the list beside the files: Recent, folders, Trash, drives and
phones.

- The folders and Trash come from KDE's own list, `user-places.xbel`, which
  `PlaceBook` reads and writes. Dolphin and every Open dialog share it, so a place
  you add, rename, hide or move in one shows the same in the others.
- Files shows only local folders and Trash from that list. Network and search
  places are left to Dolphin.
- A place whose folder is deleted stays until you remove it. If Files moves or
  renames the folder, the place goes with it.

### Hiding and folding

- Everything beside the files can be hidden except Home, which always shows, even
  when `user-places.xbel` marks it hidden.
- A folder or Trash is hidden in KDE's own list, so Dolphin hides it too. Recent, a
  drive or a phone is hidden in a list Files keeps in the same file, beside the
  order. Dolphin ignores that list. A drive shown there stays shown though Dolphin
  hides it.
- Show or hide places lists every item, hidden ones too, in the side bar's order.
- Places and Drives each have a line that folds them. Drives has its line only
  while the drives are together at the end. Home stays when Places is folded. The
  folds are kept in Files' settings.

### Order

- You can put everything beside the files in any order. Until you move something,
  Recent comes first and the drives come last, under a line.
- KDE has nowhere to keep that order, so Files saves it in the same file, beside
  the places. A drive is saved by its file system's ID, and a phone by its name or
  KDE Connect's ID.
- A drive or phone that isn't plugged in keeps its spot.
- Moving a place in Dolphin moves it among the places here. Recent and the drives
  stay where they are.
- A new place goes after the last place, and a new drive after the last drive.
- Files reads the list again before each change. Two Files windows, or Files and
  Dolphin, can't undo each other's changes.

### Drives

- Built-in drives come first at the start. Files lists the drives that KDE's file
  dialogs and Dolphin list, using KDE's rule on what Solid, its hardware library,
  reports. A drive hidden in Dolphin's places, by itself or with its group, starts
  hidden here too, and waits in Show or hide places.
- Drives that share a name are told apart by their ID.
- Other drives mounted under `/run/media`, `/media` or `/mnt` are found in the
  system's list of mounts. Files doesn't call `statvfs` or test whether they answer.
- The list follows drives as they come, go, mount and unmount.
- A mounted drive's free space is read off the GUI thread, at most every half
  minute. Network mounts are never read.
- Files first asks Solid when Files opens, never while the launcher starts.
- Files doesn't use KDE's places model. When a lookup fails, that model shows a
  widget message box, which crashes the launcher.
- Solid mounts a drive when you open it.
- You can eject a plugged-in drive once it's mounted. Files unmounts it and powers
  it off if the system can, or ejects the disc. If one of Files' own jobs is using
  the drive, the eject waits for the last one to end.
- When a drive unmounts or leaves, every tab showing or searching it goes Home.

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
- A request opens Search on Files, even if a Files window is open. You can't reach
  Search's other screens until you choose or cancel.
- The top line says what the application wants, such as "Open a picture", "Save a
  file" or "Choose a folder", and which application asks. It takes the place of
  the modes, Expand and Pop out.
- Only what the application accepts is listed, by its name patterns and types,
  with every folder. If it asks for a folder, only folders are listed. The type
  button changes which of its types is listed, and Files sends back the one that
  is on.
- Files looks for the folder an application names without waiting for it. If the
  folder is gone, or on a drive that never answers, Files stays on the folder it
  was showing.

### Size and place

The size is `pickSize` in `qml/Launcher.qml`.

| What | Value |
| --- | --- |
| Width | 680 px |
| Height | 624 px |
| Files across | Four, beside the places with their names showing |

- It has this size from the first frame, on every display and in every folder.
  Only a smaller screen trims it.
- It opens centered over the window that asked. If that window isn't at least
  32 px larger on every side, or there is no window, it opens in the middle of the
  screen.

### Choosing

- You can choose several only if the application takes several, and that ends with
  the request. Files are ticked, and folders still open.
- Double-click, Enter or a second tap sends a file to the application. A folder
  opens.
- A name too long for its tile runs onto a second line, where its size would be,
  and keeps its ending. In Files opened from Search, names keep to one line.
- If the drive you're choosing from goes away, Files shows Home and says so before
  anything else. Nothing can be saved or opened until you close that message. The
  name you typed stays.
- A click beside the window cancels, except while you're saving or have several
  files chosen. That way you don't lose the name or the choice.
- Cancel, ×, Esc, closing Search any other way and the portal's Close all tell the
  application that nothing was chosen. A second request cancels the first.
- Choosing never copies, moves or opens anything.

### Saving

- When saving, the name is selected up to its ending. Choosing a file copies its
  name. Files asks before it replaces a file with the same name.
- You can only save into a folder. If a folder can't be written to, Files says so
  before it answers the application. Typing a folder's name opens that folder. A
  slash is never part of a name.
- If the application offers several formats, the type button shows them on the line
  under the name. With the on-screen keys up, the two share a line.
- A name with no ending gets the format's ending, and choosing another format
  changes it. An ending you type stays. If it belongs to another format, Files
  switches to that format.
- A format that covers several kinds of file, or any file, adds no ending.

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

### Jobs

- Copying, moving, making a folder, renaming, Trash, restoring and drops between
  folders are KIO jobs that run in the background, side by side. Each has an ID,
  progress, and the Pause and Cancel it supports. No action waits for another job.
- In a copy or move of several files, one that can't be read is skipped and the
  rest go on. The job ends by saying what was left behind, in Files and in
  Ambient.
- Any other error, or a single file that can't be read, stops the job with a
  message. Items already done stay, and the job says it finished only in part.
- A move to another drive removes each original only once its whole copy is on
  that drive. If the drive fills up or is pulled out halfway, every file is still
  whole on one side or the other.
- KIO stops watching the folders a move takes from, and watches them again only if
  the move ends without being stopped. If you stop it, Files starts the watching
  again and looks once for what had already gone.
- The line beside the row's buttons is about the last thing done. Going to another
  folder, tab or search clears it, unless a job is still running.

**Stopping a paused copy.** KIO finishes writing the file it's on, even while the
copy is paused. If you stop the copy then, Files deletes that file once, and only
if it can prove all of this:

- It's the same file that was there when you stopped, and it was made while the
  job ran.
- It has the size and time of its original. If it was cut short, it holds nothing
  that its original doesn't.

If the file was edited or made again, takes too long to check, or is on a drive
that records too little to tell, it stays and Files names it.

### When a name is taken

No job is ever given an overwrite flag. If a name is taken, Files asks one question
at a time, and whether to do the same for the rest:

| Answer | What happens |
| --- | --- |
| **Replace** | The new file takes the old one's place, and the old one goes to Trash |
| **Merge** | Shown instead of Replace for a folder. The two folders become one |
| **Skip** | The old file stays, and the new one isn't copied |
| **Keep both** | The new file gets the name KDE suggests |
| **Stop** | The job stops |

- Nothing is replaced unless you choose Replace. A folder never replaces a file.
- A question ignores every press for a moment after it opens, so the second click
  of a double-click can't answer it.

Replace works in this order, so a copy that fails or stops leaves the old file in
its place:

1. The new file arrives beside the old one, under the next free name KDE suggests.
2. Once the new file is whole, Files moves the old one to Trash.
3. The new file takes the old one's name.

- If the new file can't take the name at step 3, Files brings the old one back out
  of Trash. If that fails too, Files says the old one is in Trash, and Undo brings
  it back.
- If Trash refuses the old file at step 2, Files asks again and gives the reason.
  **Replace for good** deletes the old file. Any other answer keeps both. Keep both
  stands where Replace was.

### Copy, cut and rename

- Copying leaves the originals. Paste moves files only if KDE's clipboard says they
  were cut. After a move, the clipboard is cleared only if it still holds the same
  files.
- Nothing you can't see stays chosen. A file is let go when the text you type
  leaves it out, when it's gone, or when it's hidden again. A question about files
  that have all gone closes.
- A name can't be empty, `.` or `..`, and can't contain a slash or a NUL. Rename
  checks its target, so choosing another file meanwhile can't rename the wrong
  one.

### Dragging inside Files

What a drop on a folder, a place or a mounted drive does:

| When you let go | What happens |
| --- | --- |
| With Shift | Moves |
| With Ctrl | Copies |
| With Ctrl and Shift | Links |
| With no key | Asks: Move here, Copy here or Link here |
| With no key, if KDE is set to move files on one drive without asking | Moves on the same drive, and copies to another |

- The KDE setting is `DndBehavior=MoveIfSameDevice`, in the `KDE` group of
  `kdeglobals`.
- Files reads the system's list of mounts to tell whether two folders are on one
  drive. It never touches the drive to find out.
- A drop checks where the files come from and where they go, and ignores
  duplicates. A folder can't go into itself or into a folder inside it, and Files
  says so.

### Dragging between applications

- **Out of Files:** the files are offered as a copy only, as the addresses of
  items still in the list. They go to KDE's document portal too, so that a
  sandboxed application can read them. The launcher keeps running until the other
  application takes or refuses them.
- **Into Files:** always a copy, whatever the other application offers, into the
  folder shown or a folder in the list. Only local files and web addresses are
  accepted. A file already in that folder is left alone, and so is a folder
  dropped into itself or a folder inside it. A name already taken asks, as Paste
  does.

### Trash

- Delete and **Move to Trash** ask first. Dropping files on Trash doesn't. If
  Trash fails, Files never deletes the files for good instead.
- In Trash, Files deletes for good only after asking:
  - **Empty Trash**, in the folder's menu, says how many items and how much space.
    It also forgets the records described below.
  - **Delete for good** applies to the items chosen in Trash.
- Outside Trash, only two things delete for good: **Replace for good**, and Undo of
  a link or of a new file that is still empty.
- **Restore**, in Trash, uses KIO to put the chosen items back where they came
  from.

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

### Compress and Extract

These are Ark's own jobs. Plasma tracks them, so Ambient shows their progress.

- Files starts Ark and waits for it to end. Ark goes on if Files closes first.
- When Ark ends, Files looks for what is new in the folder and names it, or says
  nothing was made. If there's one new item and Files still shows that folder, it
  is chosen.

## Undo

Undo takes back what Files did, the latest first, since Search started. All of
Files' windows share one list of the last 50 actions. There's no redo.

It covers copying, moving, linking, renaming, new folders, new files and moving to
Trash. Each file is recorded as it's done, so a job that stopped or failed halfway
is taken back as far as it went.

| What Files did | What Undo does |
| --- | --- |
| Copied a file | Moves the copy to Trash, if the original is still there and both have the same time and size |
| Copied a whole folder | Moves the copy to Trash in one piece, if everything in it still matches. If not, checks each file |
| Replaced a file | Also brings the old file back from Trash, once the new one is gone |
| Moved or renamed | Puts it back where it was |
| Made a link, or an empty new file | Deletes it, if it hasn't changed |
| Made a folder | Removes it, if it's empty |
| Moved to Trash | Restores it from Trash |

- Undo asks nothing and never overwrites. What can't go back stays where it is, and
  Files names it.
- If Trash refuses a copy, the copy stays.
- Files offers what stayed once more, then drops it from the list.
- Emptying Trash removes the records of what was in it.
- The steps are KIO jobs. KIO's own undo manager is part of its widget library,
  and this process can't show that library's questions.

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

What Files doesn't do is in [LIMITATIONS.md](LIMITATIONS.md).
