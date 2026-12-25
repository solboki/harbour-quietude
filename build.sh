#!/bin/sh
# Builds the RPM on the phone from the working tree: sh build.sh [output directory]
set -e
cd "$(dirname "$0")"
out="${1:-$HOME/Downloads/harbour-quietude}"
version=$(awk '/^Version:/ {print $2}' rpm/harbour-quietude.spec)
top="$(mktemp -d)"
trap 'rm -rf "$top"' EXIT
mkdir -p "$top/SOURCES"
stage="$top/harbour-quietude-$version"
mkdir "$stage"
for item in * ; do
    [ "$item" = build ] || cp -a "$item" "$stage"/
done
tar -cjf "$top/SOURCES/harbour-quietude-$version.tar.bz2" -C "$top" "harbour-quietude-$version"
# The phone's own tools cannot run the post-install scripts of rpmbuild.
rpmbuild -bb --nodeps --define "_topdir $top" \
    --define "__os_install_post %{nil}" --define "debug_package %{nil}" \
    rpm/harbour-quietude.spec
mkdir -p "$out"
cp "$top"/RPMS/*/*.rpm "$out"/
ls -l "$out"/*"$version"*
