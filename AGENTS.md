# Working on Tettegouche

The rules for anyone who changes this repository, person or assistant.

## Before you start

1. Read this page, `docs/ARCHITECTURE.md` and `docs/LIMITATIONS.md`.
2. Open only the other pages your change touches. `docs/README.md` lists them.
3. For anything a person sees, read the shared visual language first:
   [Itasca](https://github.com/Good-Input-Co/kadunce/blob/main/docs/ITASCA-VISUAL-LANGUAGE.md),
   in the Kadunce repository.

If you have the private Shuffle checkout beside this one, also read
`../shuffle/docs/suite/CURRENT_STATE.md` for what works today and
`../shuffle/docs/suite/SWARM.md` for work in hand. The order of work is on the
board linked from `../shuffle/AGENTS.md`. The same folder says what depends on
other repositories and which design questions are open. Old test records are
kept there too, for tracing a bug that came back or an approach that failed.
Don't plan new work from them or from Git history. Without that checkout, say
that the plan wasn't available. Don't invent an order.

## Rules for every Good Input repository

- Get the maintainer's agreement on behavior and looks before you build. Open an
  issue with your evidence, limits and alternatives. For anything people see,
  include a picture. Don't build a proposal that hasn't been agreed.
- Change only what was asked for. Report anything else you find.
- Nothing merges until the maintainer has accepted it on their own PC, even when
  every test passes. If it can't be seen there, say so, say how you tried it, and
  wait for a yes.
- If these pages don't answer a question, ask the maintainer. Don't guess.
- One person or assistant changes the code in a repository at a time. Anyone
  else only reviews, or works on different files.
- Reproduce a bug before you fix it, and measure what causes it.
- Never depend on Shuffle's private features. Tettegouche must do everything it
  promises on any KDE Plasma desktop, without Shuffle or its dock. Anything that
  Kadunce, Gooseberry, Split Rock or Shuffle adds turns on only when they're
  present.

## Rules for Tettegouche

- Before you change what something shows or when it appears, find where its
  information comes from and write a small test for it.
- `src/KadunceClient.h` names the D-Bus interface Search calls in Kadunce,
  `co.goodinput.Kadunce`. Never rename it here alone. A change to that name is
  versioned and made in every Good Input repository together.
- `topbar/` is a sealed copy, checked by checksum. Don't edit it here.
- When you hand out a piece of work, keep the request short: what must come out
  of it, the pages that apply, the checks to pass, when to stop, and what is
  already allowed.

## Building and trying it

The packages you need are in the README, under Install.

```bash
tests/verify.sh
```

It runs every check and leaves the build in `build/`. It needs the Qt and KDE
packages, so it can't run on a computer without them. The text checks can:
`tests/verify-docs.py`, `tests/verify-public.py`, `tests/verify-plain-text.py`
and `tests/verify-words.py`.

## Writing

- Put every input in `docs/INPUT.md`. It opens with a table of each destination
  by the name on screen, with the touch and key that reach it. Every other
  action goes in a section below, under that name. The README's Controls table
  repeats rows of the first table. Compare the two by eye when you change
  either: `tests/verify-public.py` checks `docs/INPUT.md`, but can't read the
  README's table.
- Each page covers one subject and says what is true now. Removed text stays in
  Git history.
- Describe the software in the present tense. Plans are kept privately.
- Keep public text fit to publish: no names, approvals or approval dates, no
  chat, and no path into a real home folder. This covers documents, code comments
  and commit messages. `tests/verify-public.py` checks what it can.
- Code comments explain what the code does and why, and nothing else.

## Git history

- Commits carry no AI assistant as author or committer, and no credit lines for
  one. The `Commit credit` check enforces it.
- Work freely on your own branch, and commit as you go.
- Before you open or merge a pull request, clean up the branch. Its history
  should show product or engineering changes, not your debugging.
- Keep commits that stand for separate behavior, architecture, migration or
  design decisions. Squash failed attempts, test repairs, typo fixes, CI retries
  and forgotten files into the commit they belong to.
- Aim for one to three meaningful commits per pull request. Don't combine
  unrelated changes to get there.
- Clean up the branch before anyone installs or tests it, so that what they test
  is what gets merged. Don't rewrite it after that.
- Never rewrite history that is already on `main`.

## Checks

Run `tests/verify.sh` for every change to code, packaging, tests or documents.
GitHub doesn't build a change that touches only Markdown, so run the text checks
yourself.
