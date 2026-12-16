# <img src="https://user-images.githubusercontent.com/4319621/36906314-e3f99680-1e35-11e8-90fd-f959c9641f36.png" alt="Notepadqq" width="32" height="32" /> Notepadqq [![Quality Pipeline](https://github.com/alpham8/notepadqq/actions/workflows/quality.yml/badge.svg)](https://github.com/alpham8/notepadqq/actions/workflows/quality.yml) [![Latest release](https://img.shields.io/github/v/release/alpham8/notepadqq)](https://github.com/alpham8/notepadqq/releases/latest)

> [!NOTE]
> **This is an unofficial continuation of Notepadqq.** The original project at
> [notepadqq/notepadqq](https://github.com/notepadqq/notepadqq) is no longer maintained. This fork carries on its
> development on Qt 6: it fixes bugs, including crashes reported with recent systems, and adds features while keeping
> Notepadqq a simple, fast editor. It is not affiliated with the original maintainers, to whom all credit for
> Notepadqq goes.
>
> Report bugs and ideas in this repository's [issues](https://github.com/alpham8/notepadqq/issues).

### Links

* [What is it?](#what-is-it)
* [Download it](#download-it)
* [Build it yourself](#build-it-yourself)

#### What is it?

Notepadqq is a text editor designed by developers, for developers.

![screenshot_20180302_163505](https://notepadqq.com/s/images/snapshot1.png)

Among other things, it offers:

* Syntax highlighting for more than 100 languages, in several themes
* Multiple cursors, column selection, line operations, bookmarks and macros
* Search and replace across files, in the selection, with regular expressions
* Spell checking, `.editorconfig` support and automatic reloading of files changed on disk
* Large files: files from 100 MiB open read-only in a viewer that reads only what is on screen, so a 300 MB
  database dump opens in half a second

The [Wiki](https://github.com/notepadqq/notepadqq/wiki) of the original project has more screenshots and details.

Download it
-----------

Packages for each release are on the [releases page](https://github.com/alpham8/notepadqq/releases):

| System | Package |
|---|---|
| Debian 13, Ubuntu 26.04 | `.deb` |
| Fedora 45, openSUSE Leap 16.1, openSUSE Tumbleweed | `.rpm` |
| Any Linux (x86_64, arm64) | `.AppImage` |
| macOS (Apple silicon) | `.dmg` |

Install a package with your package manager, so that it pulls in the dependencies:

    sudo apt install ./notepadqq-<version>-debian-13-amd64.deb
    sudo dnf install ./notepadqq-<version>-fedora-45-x86_64.rpm
    sudo zypper install ./notepadqq-<version>-opensuse-tumbleweed-x86_64.rpm

The packages are not signed, so zypper asks whether to install one anyway.

The `notepadqq` packages in the distributions' own repositories and in the Snap Store are built from the original
project, not from this fork.

Build it yourself
-----

#### Get the source

    $ git clone --recursive https://github.com/alpham8/notepadqq.git
    $ cd notepadqq

#### Dependencies

You need a C++20 compiler, CMake 3.24 or newer, and these libraries with their development files:

* Qt 6.4 or newer: Core, Core5Compat, DBus, Gui, Network, PrintSupport, Svg, WebChannel, WebEngineWidgets,
  WebSockets, Widgets, and the Linguist tools
* uchardet
* editorconfig
* Hunspell

Spell checking uses the Hunspell dictionaries installed on the system, such as `hunspell-en-us`.

The release builds install them from these lists, which you can use as well (run in the source directory):

    # Debian, Ubuntu
    mapfile -t packages < .github/ci/deb-package-build-packages.txt
    sudo apt install "${packages[@]}"

    # Fedora
    mapfile -t packages < .github/ci/rpm-package-build-requires.txt
    sudo dnf install ninja-build "${packages[@]}"

    # openSUSE
    mapfile -t packages < .github/ci/rpm-package-build-requires.txt
    sudo zypper install ninja "${packages[@]}"

Building for **macOS**? Check [here](https://github.com/notepadqq/notepadqq/wiki/Compiling-Notepadqq-on-macOS).

#### Build

    notepadqq$ cmake --preset release
    notepadqq$ cmake --build --preset release

To build with debug symbols, use the `dev` preset instead:

    notepadqq$ cmake --preset dev
    notepadqq$ cmake --build --preset dev

#### Run tests

    notepadqq$ ctest --preset release

#### Install

You can run notepadqq from its build output folder. If however you want to install it, first build it
by following the above steps, then run:

    notepadqq$ sudo cmake --install build/release --prefix /usr/local

Without `--prefix`, the presets install into `build/install/<preset>` inside the source directory.

To build a `.deb` or `.rpm` package for your distribution instead, see [PACKAGING.md](PACKAGING.md).
