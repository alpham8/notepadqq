# Packaging Notes

## Canonical install layout

- executable: `/usr/bin/notepadqq`
- application data: `/usr/share/notepadqq`
- desktop file: `/usr/share/applications/notepadqq.desktop`
- metainfo: `/usr/share/metainfo/com.notepadqq.Notepadqq.metainfo.xml`
- helper for saving as root: `/usr/libexec/notepadqq/notepadqq-save-as-root` (below `CMAKE_INSTALL_LIBEXECDIR`)
- polkit policy: `/usr/share/polkit-1/actions/com.notepadqq.Notepadqq.policy`

Upstream CMake installs the real executable directly as `notepadqq` and does not install a generic launcher wrapper.

## Saving as root

"Retry as Root" runs `notepadqq-save-as-root` through `pkexec`. The policy names the helper's full path, as
configured at build time, so polkit asks for Notepadqq's own action ("Notepadqq needs administrator rights to save a
file …") instead of a generic one. Ship the helper and the policy in the same package as `notepadqq`, at the paths
CMake installs them to. polkit reads policies only from its own data directory, usually
`/usr/share/polkit-1/actions`; with another install prefix, the dialog shows polkit's generic message for running the
helper, and saving still works. Without the helper, Notepadqq falls back to running `cp` through `pkexec`, and the
authentication dialog then asks to run `cp`.

## Packager responsibilities

Distribution-specific wrappers should only be added by packagers when they are required for that package format or runtime environment.

Historically, some packages used wrappers to apply desktop-environment-specific Qt workarounds such as:

- `QT_QPA_PLATFORMTHEME=""`
- `XDG_CURRENT_DESKTOP="GNOME"`

These are not treated as upstream runtime requirements. If a downstream package still needs one of these workarounds, keep it in that package's launcher, desktop entry, or equivalent runtime configuration.

## Snap

The Snap package keeps its own launcher and Qt runtime configuration under `snap/local/`. That logic is package-specific and intentionally remains outside the upstream CMake install rules.

## Release packages

The release workflow (`.github/workflows/release.yml`) builds a `.deb` for Debian 13 and Ubuntu 26.04 and an `.rpm`
for Fedora 45, openSUSE Leap 16.1 and openSUSE Tumbleweed, each in a container of that distribution, with
`build-tools/package-linux-distro.sh`. The script configures with `CMAKE_INSTALL_PREFIX=/usr` and packages with CPack
(configured at the end of `CMakeLists.txt`); `dpkg-shlibdeps` and rpm's automatic requirements derive the dependencies
from the libraries found there. Each package is then installed on a clean system of its distribution and started.

To build one locally, run the script in a container of the distribution, for example:

```sh
podman run --rm -v "$PWD":/src -w /src registry.fedoraproject.org/fedora:45 bash -c '
    mapfile -t r < .github/ci/rpm-package-build-requires.txt
    dnf install -y ninja-build "${r[@]}"
    build-tools/package-linux-distro.sh RPM fedora-45 dist'
```

GitHub often cancels macOS jobs for lack of a runner. `tools/github-ci.py` reruns them until they ran: `merge` merges
pull requests once all their checks passed and can dry-run the release workflow afterwards, `release` follows a release
run until the release is published. `tools/github-ci.py --help` describes both.

A release needs `POINTVERSION` in `src/ui/include/notepadqq.h` to equal the version in `CMakeLists.txt`, without
"+git", and the tag to be `v` plus that version; the script refuses to package a release otherwise.
