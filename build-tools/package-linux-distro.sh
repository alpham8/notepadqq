#!/bin/bash
# Builds a .deb or .rpm package of Notepadqq for the distribution this runs on.
#
# Usage: package-linux-distro.sh <DEB|RPM> <distribution label> <dist dir> [release tag]
#   distribution label  Goes into the file name, e.g. "debian-13" or "opensuse-tumbleweed".
#   release tag         If given, it must be "v" plus the version in CMakeLists.txt.
#
# Run it on the distribution the package is for: the package's dependencies are the library versions found there.
set -euo pipefail

declare -r generator="$1"
declare -r label="$2"
declare -r dist_dir="$3"
declare -r tag="${4:-}"
declare -r build_dir="build/package-${label}"

case "$generator" in
    DEB) declare -r extension="deb" ;;
    RPM) declare -r extension="rpm" ;;
    *)
        echo "Unknown package type: $generator (expected DEB or RPM)" >&2
        exit 1
        ;;
esac

cmake -S . -B "$build_dir" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=/usr \
    -DNQQ_BUILD_TESTS=OFF

version="$(sed -n 's/^set(CPACK_PACKAGE_VERSION "\(.*\)")$/\1/p' "$build_dir/CPackConfig.cmake")"
if [[ -z "$version" ]]; then
    echo "Could not read the version from $build_dir/CPackConfig.cmake" >&2
    exit 1
fi
if [[ -n "$tag" && "$tag" != "v$version" ]]; then
    echo "Release tag $tag does not match the version $version in CMakeLists.txt" >&2
    exit 1
fi
# The version the program shows is kept separately; a release must not say "+git".
app_version="$(sed -n 's/^#define POINTVERSION "\(.*\)".*$/\1/p' src/ui/include/notepadqq.h)"
if [[ -n "$tag" && "$app_version" != "$version" ]]; then
    echo "POINTVERSION $app_version in src/ui/include/notepadqq.h does not match the version $version" >&2
    exit 1
fi
man_version="$(sed -n '1s/^\.TH NOTEPADQQ "1" "[^"]*" "\([^"]*\)".*$/\1/p' support_files/manpage/notepadqq.1)"
if [[ -n "$tag" && "$man_version" != "$version" ]]; then
    echo "The manpage support_files/manpage/notepadqq.1 says version $man_version, not $version" >&2
    exit 1
fi

cmake --build "$build_dir" --parallel
(cd "$build_dir" && cpack -G "$generator")

mkdir -p "$dist_dir"
shopt -s nullglob
declare -a packages=("$build_dir"/*."$extension")
if [[ ${#packages[@]} -ne 1 ]]; then
    echo "Expected exactly one .$extension in $build_dir, found ${#packages[@]}" >&2
    exit 1
fi

if [[ "$generator" == "DEB" ]]; then
    arch="$(dpkg --print-architecture)"
else
    arch="$(rpm --eval '%{_arch}')"
fi
declare -r target="$dist_dir/notepadqq-${version}-${label}-${arch}.${extension}"
mv "${packages[0]}" "$target"
echo "Built $target"
