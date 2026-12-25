#!/bin/sh
# Builds the application and its RPM on the phone: sh build.sh [output directory]
set -e
cd "$(dirname "$0")"
src="$PWD"
out="${1:-$HOME/Downloads/harbour-quietude}"
mkdir -p build
(cd build && qmake "$src/harbour-quietude.pro" && make -j4 \
    && rm -rf root && make install INSTALL_ROOT="$src/build/root")
top="$(mktemp -d)"
trap 'rm -rf "$top"' EXIT
rpmbuild -bb --define "_topdir $top" --define "_sourcedir $src" \
    rpm/harbour-quietude.spec
mkdir -p "$out"
cp "$top"/RPMS/*/*.rpm "$out"/
ls -l "$out"
