# What Tettegouche doesn't do

Limits you may run into, and features we've decided against.

## Limits now

- **Desktop:** it needs KDE Plasma 6.7 or newer on Wayland. The install is tested
  only on Arch Linux and CachyOS.
- **Files:**
  - Network folders open in Dolphin.
  - Its search looks at names, not at the words inside files.
  - It can take back only what it did to files, not what other applications did.
    [FILES-CONTRACT.md](FILES-CONTRACT.md) says what that covers.
  - iPhones haven't been tested.
- **Apps:** its own window has no Actions button, so you change the order, the
  icon size and hidden applications from Apps in Search.
- **Details under a setting:** see [RELATED-SETTINGS.md](RELATED-SETTINGS.md)
  § What it doesn't show.

## Not planned

- **Ambient:**
  - Camera or microphone in use
  - Phone calls through KDE Connect
  - System updates installing
- **Files:**
  - Split view, a terminal panel, a folder tree and information panels
  - List and details views
  - A command that deletes for good outside Trash
  - Acting as administrator
  - Tags and ratings
  - Batch rename
  - Version control
  - Browsing inside archives
