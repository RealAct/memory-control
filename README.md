# Memory Control

A lightweight RAM monitor and control app for **Deepin** and other **Debian-based** desktops.
See how your memory is used, find the apps that use the most of it, and free it up in one click,
from a clean, Deepin-style window, the system tray, or a live gauge right on the dock icon.

![Overview](docs/screenshots/overview.png)

## Features

- **Memory overview**: a live gauge with app memory, cached files, free memory and swap,
  plus the kernel's memory-pressure signal (PSI) and a short usage history.
- **Apps by memory**: running apps grouped and ranked by the memory they alone keep resident,
  with names and icons from their `.desktop` files, search, and **Quit** / **Force Quit** for your own apps.
- **Free Up Memory**: asks the kernel to drop clean caches and compact memory. Standard
  (file cache) or Deep (also dentries and inodes). Goes through polkit, see [Security](#security).
- **Automatic cleanup**: optionally frees memory on its own every 1, 5, 10, 15, 20, 25 or 30 minutes,
  with an optional notification each time (Options → Automatic cleanup).
- **Live dock icon**: the dock icon can show current RAM usage as a gauge that turns orange
  and red as memory fills up, or the plain app icon (Options → Dock icon).
  Deepin's dock only draws the icon named in the app's launcher file, so on Deepin the app
  writes a per-user copy of that file (`~/.local/share/applications/io.github.realact.MemoryControl.desktop`)
  pointing at the live gauge, at most every 15 seconds. The copy is removed when the app quits or
  the plain icon is chosen, and a launcher file you made yourself is never touched.
- **System tray**: current usage at a glance, plus Open, Free Up Memory, Clean Junk Files,
  Options, About and Quit.
- **Alerts**: a desktop notification, with a Free Up Memory button, when usage stays above a
  threshold you choose.
- **Disk cleanup shortcuts**: Junk files, Large & old files, Duplicates and App leftovers open the
  companion disk cleanup app (see below).
- **Deepin look**: built with DTK when available, so it gets Deepin's rounded windows,
  blur-behind translucency, light/dark theme and accent colour. Without DTK it builds as a
  plain Qt app with the same layout.

| Apps | Disk cleanup | Options |
|---|---|---|
| ![Apps](docs/screenshots/apps.png) | ![Disk cleanup](docs/screenshots/disk-cleanup.png) | ![Options](docs/screenshots/options.png) |

| About | Credits |
|---|---|
| ![About](docs/screenshots/about.png) | ![Credits](docs/screenshots/credits.png) |

Screenshots are from a headless test session without a compositor or icon theme; on Deepin the
window is translucent with blur and app icons come from the system theme.

## Languages

The app follows the system language. English and **Spanish** are included; the desktop entry
and the polkit password prompt are translated too. To add a language, copy
`translations/memory-control_es.ts`, rename it for the new locale (for example
`memory-control_fr.ts`), translate it with Qt Linguist, and rebuild: every `translations/*.ts`
is compiled and embedded automatically. Refresh the source strings with
`lupdate -no-obsolete -locations none src -ts translations/*.ts`.

## Lightweight by design

- Native C++/Qt Widgets: no web engine, no QML, no scripting runtime.
- One read of `/proc/meminfo` (and `/proc/pressure/memory`) per tick, every 2 s by default and
  every 5 s or more while the window is hidden. The per-process scan only runs while the
  window is visible, and its data is dropped when the window closes.
- The main window is created on first use, so a session started with `--background` only costs
  the tray icon. Measured on Qt 6: about 3.5 MB of private memory in the tray, about 5 MB with
  the window open (the DTK build adds DTK's own shared libraries).
- The dock icon is redrawn only when the rounded percentage changes.

## Security

- **The app never runs as root** and refuses to start if it is.
- The single privileged action, dropping caches, is done by a separate ~100-line C helper,
  `/usr/libexec/memory-control/memory-control-helper`. It is **not setuid**; the app runs it through
  `pkexec`, and the polkit action `io.github.realact.memorycontrol.free-memory` requires an
  administrator password (`auth_admin_keep`) for active local sessions and denies everything else.
- The helper accepts exactly `free-memory 1` or `free-memory 3`, clears its environment, closes
  inherited file descriptors and writes only to `/proc/sys/vm/drop_caches` and
  `/proc/sys/vm/compact_memory` (opened with `O_NOFOLLOW`).
- **Quit / Force Quit** only work on your own processes. Before signalling, the app pins the process
  with a `pidfd` and checks its owner and start time, so a recycled PID can never be hit.
- The disk cleanup app is started with an argument list (no shell), and its configured command
  must be a bare program name on `PATH` or an absolute path to an executable file.
- Single-instance activation uses the session D-Bus, which only the same user can reach.
- Built with `-fstack-protector-strong`, `_FORTIFY_SOURCE`, full RELRO, PIE, stack-clash and
  CET protection.

- The scheduled **automatic cleanup** uses a second polkit action,
  `io.github.realact.memorycontrol.auto-free-memory`, matched on the helper's first argument. It is
  denied by default, and the bundled rule `/usr/share/polkit-1/rules.d/50-io.github.realact.memorycontrol.rules`
  allows it without a prompt only for administrators (`sudo`, `wheel` or `admin` group) in an active local
  session, so nobody gets a password prompt every few minutes. If it is refused, the app switches the
  option off and says why.

Administrators who want to allow freeing memory without a password can add a polkit rule, for example
`/etc/polkit-1/rules.d/50-memory-control.rules`:

```js
polkit.addRule(function(action, subject) {
    if (action.id == "io.github.realact.memorycontrol.free-memory" &&
        subject.active && subject.local && subject.isInGroup("sudo"))
        return polkit.Result.YES;
});
```

A note on "freeing" memory: Linux uses spare RAM as a file cache and gives it back automatically
when apps need it, so dropping caches mostly helps before starting something big or when measuring.
Memory Control shows cached memory separately so the numbers are honest.

## The companion disk cleanup app

The disk cleanup tools open a sister app that will be built separately. Memory Control runs it as:

```
<command> --module=<junk|large-files|duplicates|leftovers|overview>
```

The command defaults to `disk-control` and can be changed in Options → Disk cleanup app. Until it
is installed, the Disk Cleanup page says so and the buttons explain what is missing.

The full contract for whoever builds that app (launch arguments, security, packaging and visual
style) is in [docs/SISTER-APP.md](docs/SISTER-APP.md).

## Building

Deepin 23 / Debian 12 / Ubuntu 22.04 or newer:

```sh
sudo apt install build-essential cmake qtbase5-dev libqt5svg5-dev qttools5-dev qttools5-dev-tools libdtkwidget-dev
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr -DCMAKE_INSTALL_LIBEXECDIR=libexec
cmake --build build -j
ctest --test-dir build      # run as a normal user
sudo cmake --install build
```

Options:

| CMake option | Default | Meaning |
|---|---|---|
| `MC_DTK` | `AUTO` | Use DTK for the native Deepin look (`ON`, `OFF`, `AUTO`). |
| `MC_QT6` | `OFF` | Build against Qt 6 (and DTK 6 when found) instead of Qt 5. |
| `MC_BUILD_TESTS` | `ON` | Build the unit tests. |

Qt 6 without DTK: `sudo apt install qt6-base-dev qt6-svg-dev qt6-tools-dev qt6-tools-dev-tools qt6-l10n-tools` and add `-DMC_QT6=ON`.

### Debian package

Ready-made packages for **Deepin 23**, **Deepin 25** and **Debian 12** are built by the
`packages` workflow on every push to `main` (Actions → packages → Artifacts), and attached to a
GitHub release when a `v*` tag is pushed. Install the one matching your system with
`sudo apt install ./memory-control_<version>_amd64_<target>.deb`. A package built on one
distribution generally won't install on another, because library package names differ.

To build one yourself, on the system you want to install it on:

```sh
sudo apt install devscripts debhelper
dpkg-buildpackage -us -uc -b
sudo apt install ../memory-control_0.1.0_amd64.deb
```

### Making a release

Bump the version in `CMakeLists.txt` (`project(... VERSION x.y.z)`), `debian/changelog` and the
AppStream `<releases>` entry, and merge that to `main`. That's all: the `packages` workflow sees a
version with no tag yet, builds the Deepin 23, Deepin 25 and Debian 12 packages, and publishes
release `vX.Y.Z` with them attached a few minutes later.

Publishing a release by hand on GitHub (or pushing a `vX.Y.Z` tag) still works, but the tag must
point at a commit that already has the matching version, or the build refuses it.

## Usage

```
memory-control               # open the window (or raise the running one)
memory-control --background  # start in the tray, e.g. at login
```

"Launch at login" in Options writes an XDG autostart entry that uses `--background`.

## Layout

```
src/core/      memory and process parsing, no GUI (unit tested)
src/           controller, monitor, tray, dock icon, polkit runner, settings
src/ui/        main window, pages, dialogs and custom-painted widgets
helper/        the privileged helper (plain C)
data/          desktop entry, polkit policy, AppStream metadata, icons, man page
debian/        Debian packaging
tests/         unit tests and helper input tests
```

## Credits

Created by Eli Linares for [deepinenespañol.org](https://deepinenespañol.org/) ·
[realact.net](https://realact.net)

## License

GPL-3.0-or-later. See [LICENSE](LICENSE).
