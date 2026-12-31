# Talking to Search

Tap the microphone beside the panel's dot, say it, and stop. "Open" and an
application's name opens it; anything else is in Search's field as if typed
there. [`INPUT.md`](INPUT.md) lists what starts it and what ends it; this document
owns how it listens and what it promises.

## What is promised

- The microphone opens only when asked: a tap on the one beside the panel's dot
  or in Search's field, or Space held with nothing typed.
- The one beside the dot is off until it is turned on in the settings.
- It closes by itself a little over a second after the last word, or after two
  and a half where only "open" or the like was said. Without a word it closes
  after eight seconds, and never stays open longer than one minute. One more
  tap, `Enter`, `Esc`, Search closing or another window taking the keys closes
  it sooner. Held Space closes it on letting go.
- The field, or the island beside the dot, says what it is doing: getting ready, listening, the words as they
  are heard, and then what came of them. Asked to open something, it never stays
  silent: it opens, comes forward, or says why not.
- Beside a full dock the island has no room for words: it shows the wave or the app's picture, and the words stand
  above the microphone, whole.
- Nothing said is written to disk or to a log, and nothing leaves the computer.
  The words go into the field and from there wherever typed words go.
- What was said changes nothing by itself. A reminder, a switch or a result
  waits for `Enter` or a tap, as when typed. The one exception is asked for
  outright: "open" and an application's name opens it, or brings it forward
  where it is open already.
- The microphone beside the dot may be turned on before the voice package is here,
  as Settings does while it downloads: it shows by itself once the package is.
- Without the voice package nothing of this shows, and the dot, the field and
  Space do what they did.

## The parts

`shuffle-voice`, from an optional package, is the program that hears: it opens
the microphone, turns speech into words with a model on the computer, and is
shown by the desktop's own microphone sign while it does. `VoicePlace` holds the
two fixed paths it is run from; it is never looked for along `PATH`.

`VoiceClient` starts it and speaks to it over its own input and output: `listen`,
`start`, `stop` and `drop` one way, `level`, `words`, `ended`, `final` and
`problem` the other. Told to `listen`, the program itself decides when what is
said has ended; told to `start`, it waits for `stop`. `VoiceClient` sends off one
that hears nothing at all for ten seconds.
The program stays ready for two minutes after the last time, its microphone
shut, and then leaves with its memory.

In Search's field, `VoiceHold` is what starts it and what comes of it. Beside the
dot, `PearlVoice` is, in the panel's process, and `VoicePearl` draws it. Each runs
a `VoiceClient` of its own, so what is said there crosses no bus while it is
said. `VoiceWater` draws the voice in both. A desktop may seat the microphone further
along a row of its own ([AMBIENT-CONTRACT.md](AMBIENT-CONTRACT.md) § Host settings); its island
still comes out beside the widget.

`PearlVoice` starts an application itself. It asks Search only what Search knows:
whether the application is open (`applicationOpen`), and to bring it forward
(`bringApplication`). Everything else it hands to Search as `said`, with what
`VoiceClient::meaning` made of it, and Search opens with it in the field. That
goes for a settings page, a name two applications share, and a name it isn't
sure of, which Search asks about.

Search answers all of these only for the program that owns
`org.kde.plasmashell`, and refuses anyone else.

Open, Search's window lies over the panel. The panel tells it where the
microphone is with `pearlAt`, refused from anyone else likewise, and a tap there
is a tap on the field's own.

While it listens the panel has the keys, so `Esc` can forget it. Another window
taking them forgets it too. As it ends the panel gives them back to the window
that had them, through Plasma's window list: Plasma itself does so only for `Esc`.

## From speech to the field

- The full stop speech ends with is dropped, so "at 3." is read as "at 3". The
  one in "7 a.m." stays. "Please" goes too.
- Speech writes small numbers as words. The quick actions read a time either
  way, "at three" as "at 3" (`src/QuickActions.h`); the field keeps the words.
- "Open", "launch", "find", "search for", "look for" and "show me" before a name
  are left out of the field.
- After "open" or "launch", the application of exactly that name opens; failing
  that, the settings page of exactly that name, the first where there are two;
  failing that, the only application whose name begins with it. Two that could
  be meant, or none, leave the results to choose from, and the field says so. Typing before the
  results are in calls it off.

## Names on this computer

The speech model writes the words it knows, so "Krita" comes back as "creator".
`VoiceNames` lists the applications, settings pages and folders at home, and
`VoiceClient` hands the names to `shuffle-voice` as it starts. For each short
thing said, the program answers with the one name likeliest for that sound, how
far behind the written words it is, and how far ahead of the next name.
`VoiceClient::meaning` decides what that is enough for:

- Heard as written, a name needs none of this. Heard in pieces, "Fire, fox", it
  goes in the field as it is written.
- Clearly ahead and close, it takes the words' place in the field, and "open"
  opens it. "Open" itself may be misheard, "Up and Dolphin", or run into the
  name, "Opencade" for Kate, but one word that doesn't begin with "open" never
  opens anything. A comma after "open" counts for nothing.
- Asked to open, a name that sounds as likely as the words written needs to be
  less far ahead of the others.
- Further off, the words stay as heard, nothing opens, and the application or
  settings page is the first result until something else is typed. Asked to
  open it, the field asks whether it was meant, and `Enter` says yes. For a word
  or two this is generous, as the person still chooses.
- Otherwise the words are only words: "Open the door" opens nothing.

An application of two words or more is listened for by its first word too, where
that has five letters or more, so "Output" finds Output Browser. A first word
opens only when it sounds nearer than a whole name must, as "Outlook" is not far
from "Output". Two applications that share one are left to choose from.

The bars were set by counting about 60 computer voices, then checked on
others with other names. Move one only with a count.

## Limits

The model hears English. A name on this computer that sounds nearly like one
that is not here can be taken for it, as Output for "Outlook" in some voices. Two applications
that sound alike, such as Contacts and Kontact, are left to choose from.
