# Disk Control: the sister-app contract

This is the one page a Disk Control project needs from Memory Control. Disk Control is the
disk and junk cleaner that Memory Control opens from its Disk Cleanup page and tray menu.
Everything under "What Memory Control does" describes the code as of v0.2.4
(`src/sisterapp.cpp`, `src/controller.cpp`, `src/ui/diskpage.cpp`, `src/settings.cpp`).
The other sections are the expectations Disk Control should meet to fit in.

Created by Eli Linares for [deepinenespañol.org](https://deepinenespañol.org/) · [realact.net](https://realact.net)

## The contract in one line

```
disk-control --module=<junk|large-files|duplicates|leftovers|overview>
```

Disk Control must install an executable named `disk-control` on the `PATH` (for a .deb,
`/usr/bin/disk-control`) and accept that single argument.

## What Memory Control does

### Finding the app

- The command comes from the setting `disk/app` in `~/.config/memory-control/memory-control.ini`,
  shown in Options → Disk cleanup app. It defaults to `disk-control` when empty.
- A bare name must match `^[A-Za-z0-9._+-]+$` and is looked up on `PATH`
  (`QStandardPaths::findExecutable`). An absolute path must be a regular, executable file.
  Anything else (arguments, spaces, shell characters, relative paths) counts as "not installed".
- Memory Control does **not** look for a `.desktop` file, a D-Bus name or an app ID. Only the
  executable matters. Disk Control should still ship its own `.desktop` file so users can open it
  from the launcher.

### Launching

- Started with `QProcess::startDetached(program, {"--module=<name>"})`: one argument, no shell,
  no extra environment, no working directory set, as the same unprivileged user.
- Memory Control does not wait for it, read its output or check its exit code. It only reports a
  failure if the process could not be started at all.
- Every click starts a new process. Memory Control does not check whether Disk Control is already
  running, so Disk Control should be single-instance (see below).

### Which button sends which module

| Where in Memory Control | Argument |
|---|---|
| Disk Cleanup page → Junk files → Open | `--module=junk` |
| Disk Cleanup page → Large & old files → Open | `--module=large-files` |
| Disk Cleanup page → Duplicates → Open | `--module=duplicates` |
| Disk Cleanup page → App leftovers → Open | `--module=leftovers` |
| Tray menu → Clean Junk Files… | `--module=junk` |
| (no button yet) | `--module=overview` |

`overview` is part of the contract and is the fallback value in the code, but no button sends it
today. Disk Control should open its overview for `--module=overview`, for no argument, and for any
module name it does not recognise, rather than failing.

### When Disk Control is not installed

- The Disk Cleanup page shows a banner: the disk cleanup app ("disk-control") is not installed yet,
  the tools will open it once it is available, and the command can be set in Options.
- Clicking a tool button shows an information dialog saying the same thing. Nothing crashes and
  nothing is installed automatically.
- If the program exists but cannot start, a warning says "Could not start “disk-control”."
- Options shows "Found: /usr/bin/disk-control" or "Not found…" live as the command is typed.

Memory Control's `.deb` does not depend on or recommend `disk-control`. If Disk Control ships,
a `Suggests: disk-control` line can be added to Memory Control in a later release.

## What Disk Control should do

### Command line

- Accept `--module=junk|large-files|duplicates|leftovers|overview` and open straight to that tool.
- Be single-instance: if it is already running, a second launch should bring the existing window
  to the front and switch it to the requested module, then exit. (Qt: a `QLocalServer`, or a
  session D-Bus name such as `io.github.realact.DiskControl` if it uses DTK's `DApplication`
  single-instance support.) This is the only way a second click in Memory Control can change the
  module of an open window.
- Never treat the argument as a path or pass it to a shell.
- Suggested IDs, to match Memory Control's `io.github.realact.MemoryControl`:
  app ID and `.desktop` file `io.github.realact.DiskControl`, polkit actions under
  `io.github.realact.diskcontrol.*`. These are a suggestion; only the `disk-control` binary name
  is fixed by Memory Control.

### Security

Memory Control's model (see [SECURITY.md](../SECURITY.md)), which Disk Control should follow:

- The GUI runs as the user and refuses to run as root. No setuid binaries.
- Cleaning the user's own home folder (caches, thumbnails, trash, large files, duplicates, leftover
  config) needs no privileges at all. Most of Disk Control should work this way.
- Anything outside the home folder (APT cache, system logs, journal vacuum, old kernels) goes
  through a small helper in `/usr/libexec/disk-control/`, started only with `pkexec` and a polkit
  action. Memory Control's helper is the pattern: a fixed vocabulary of verbs, no paths or
  free-form text from the GUI, no environment passed through
  (`helper/memory-control-helper.c`, `data/io.github.realact.memorycontrol.policy.in`).
- Polkit defaults: `auth_admin_keep` for actions the user starts by hand. Anything automatic or
  scheduled defaults to deny, with a bundled `rules.d` file allowing local active users in `sudo`, `wheel` or `admin`, as Memory
  Control does for auto cleanup (`data/io.github.realact.memorycontrol.rules.in`).
- Deleting files: prefer moving to the trash; show what will be removed and its size before
  removing; never follow symlinks out of the scanned folder; re-check a file has not changed
  between scan and delete.

### Packaging

- Ship `.deb` packages for **Deepin 23**, **Deepin 25** and **Debian 12 (bookworm)**, built in
  the `linuxdeepin/deepin:23`, `linuxdeepin/deepin:25` and `debian:bookworm` containers. Copy
  `.github/workflows/packages.yml`: it builds all three, installs and smoke-tests each, and
  publishes a `vX.Y.Z` release when a version bump lands on `main` with no tag yet.
- Don't build release `.deb`s on Ubuntu: Ubuntu 24.04's t64 library names make them uninstallable
  on Deepin.
- Keep LTO off in `debian/rules` (`optimize=-lto`); with Qt 5 and DTK it crashes at startup.
- Same stack as Memory Control: C++17, Qt Widgets, Qt 5 by default with an optional Qt 6 build,
  DTK optional (`AUTO`) so it also builds and looks reasonable without Deepin.
- A version bump touches CMakeLists, `debian/changelog`, the metainfo and the man page together.

### Visual style

Disk Control should look like it belongs next to Memory Control:

- A DTK main window (`DMainWindow` when built with DTK, plain `QMainWindow` otherwise) with blur behind the window when the compositor supports it, falling back to an
  opaque window otherwise (`src/ui/mainwindow.cpp`).
- Follow the Deepin light/dark theme and the user's accent colour (DTK `DGuiApplicationHelper`),
  falling back to `#0081FF`. Reuse `src/theme.h` for colours: translucent cards, `good #2EC46B`,
  `warn #FF9F0A`, `bad #FF453A`; usage bars switch to warn above 75 % and bad above 90 %.
- Radii: 18 px for the window and large cards, 10 px for buttons and list rows.
- Layout: a left sidebar of icon + label pages, content as rounded cards, pill-shaped buttons.
  The four tool icons Memory Control uses (`data/icons/junk.svg`, `large.svg`, `duplicates.svg`,
  `leftovers.svg`) can be reused so the same tool has the same icon in both apps.
- Sizes must survive a large system font (Eli uses one): no fixed-height text, let windows grow
  to fit, and test with a big font before release.
- Spanish from day one: a `translations/disk-control_es.ts` chosen automatically by locale.
- Credits: About shows "Created by Eli Linares for Deepin En Español" and a Credits tab with the
  RealAct spider logo (`data/icons/spider-logo*.png`), with the credit line in every packaged file
  (see `src/credits.h`).
