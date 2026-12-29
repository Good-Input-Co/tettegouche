# Details under a setting

When Search finds one of KDE's settings pages, it can show a few rows of current
information underneath, such as connected Bluetooth devices. This page lists
those rows and where they come from. The rows are read-only.

## What it can show

| Setting | Rows |
| --- | --- |
| Bluetooth | Names of connected devices |
| Sound | Outputs and microphones, and whether each is muted or in use. Monitor sources are left out |
| Networking | Names of active connections, including VPNs. Loopback and bridges are left out |
| Displays | Connected outputs, with mode and scale, or that one is off |
| Power | Battery charge, and the standard power profile if the system offers one |
| Printers | Printer names, and whether each is idle, printing or disabled. Job names are never shown |
| KDE Connect | Paired devices that are in reach, if KDE Connect is installed |
| Removable storage | Plugged-in drives, and whether each is mounted. This comes from Solid's description of the drive, never from its files |
| Default applications | Browser, mail and file manager |
| Night Light | Whether it's on and active, and the current temperature if known |

Tettegouche picks the source by the setting's ID, not by its translated name.

## When it's read

- Bluetooth updates as devices connect, through BluezQt.
- Everything else is read once, the first time that setting turns up in a search.
  It isn't read again until the launcher restarts. The launcher stays running
  between searches, so a row can be out of date.
- If a service is missing, takes too long or returns something unreadable, the
  setting still works and shows no rows.

| Limit | Value |
| --- | --- |
| Time for a helper program | 2 seconds |
| Output read from a helper program | 1 MiB |
| Time for a D-Bus property | 1.5 seconds |

Helper programs run with fixed arguments and no shell. Reading a D-Bus property
never starts the service it belongs to.

## What a row does

- A setting shows up to four rows. With more than four to show, it shows three
  and a last row that says how many are left.
- Rows come after their setting in keyboard order. [INPUT.md](INPUT.md) § Related
  settings has the keys.
- Choosing a row keeps its setting chosen. Tettegouche checks that the row still
  exists before it opens anything.
- A row opens its settings page and does nothing else. It never connects, pairs,
  mounts, switches sound or displays, manages print jobs or changes a profile.

Before you add a control that changes a device, you need a stable ID for that
device and a tested interface for making the change.

## What it doesn't show

- What kind of input device something is, or whether it's turned on
- The default printer, or how many jobs are waiting
- The battery of a KDE Connect device, or devices that are offline
- The default terminal
- Night Light's schedule
- Custom power profiles. They aren't assumed to match the standard one

Storage rows open KDE's Device Actions page, not a disk manager.
