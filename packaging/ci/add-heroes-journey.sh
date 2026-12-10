#!/bin/bash
# Lay Heroes' Journey's maps, land views, sounds and sprites into a payload.
#
# The team bundled the campaign with KeeperFX in #5633, but only its .cfg and scripts
# are in the repository: the maps, land views, sounds and sprite zips go into the
# team's own package by hand. They come from two places, each pinned here by commit
# or checksum, so every build lays the same bytes:
#   - hjourney.zip, attached by the campaign's author to the team's #5633: the whole
#     campgns/hjourney/ tree the repository lacks (levels, land, media, creatures,
#     and the seven configs/*.zip sprite sets);
#   - fxdata/cat.zip and fxdata/firefly.zip from dkfans/customsprites, which #5633 made
#     required sprite zips: without them every level load logs that they are missing.
#
# Era guard: does nothing in a tree that has no campgns/hjourney.cfg, so the Flatpak
# workflow can graft this onto an older stable tag and leave that payload as it was.
# The team's own package wins: a piece its release data already carries is left alone.
# A file the payload already holds with the pinned checksum is not downloaded again;
# if the campaign's zip cannot be downloaded but the payload (built on the previous
# stable's) already holds the campaign, that copy stays, with a warning. Otherwise a
# download that fails or does not match its checksum fails the build: a payload
# quietly built without these files would hide the campaign, and adding the two
# sprite zips later would renumber custom sprites again.
#
# Usage: packaging/ci/add-heroes-journey.sh <payload-dir> <team-release-data-dir>
set -eu

P="${1:?usage: add-heroes-journey.sh <payload-dir> <team-release-data-dir>}"
UP="${2:?usage: add-heroes-journey.sh <payload-dir> <team-release-data-dir>}"
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"

HJ_URL="https://github.com/user-attachments/files/35288282/hjourney.zip"
HJ_SHA256="bc5a81a42c106cc423b5fc581d3049fd7c5704bf78ced81dd45034b3fecff66a"
CS_REV="f3a2dc97634b8c0ff9a0e713f8060642aedb9f56"
CS_URL="https://raw.githubusercontent.com/dkfans/customsprites/$CS_REV"
CAT_SHA256="3408a201d996d7af455603631adc8724c00e76554b289e17df72e732211aa1ca"
FIREFLY_SHA256="a6537b359c060706438780cd2cab6453daa00c09841e165a5892c887f99c80ec"

if [ ! -f "$ROOT/campgns/hjourney.cfg" ]; then
  echo "add-heroes-journey: this tree has no campgns/hjourney.cfg; nothing to add"
  exit 0
fi

work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

fetch() { # url sha256 out: 1 if it cannot be downloaded; a wrong checksum fails the build
  curl -fsSL --connect-timeout 30 --max-time 600 --retry 3 --retry-delay 5 -o "$3" "$1" || return 1
  if ! echo "$2  $3" | sha256sum -c --status; then
    echo "::error::add-heroes-journey: $1 does not match its pinned sha256 $2"
    exit 1
  fi
}

matches() { [ -f "$1" ] && echo "$2  $1" | sha256sum -c --status; }

# Matched without regard to case, as the engine opens them.
present() { [ -n "$(find -L "$1" -maxdepth 1 -iname "$2" -print -quit 2>/dev/null)" ]; }

mkdir -p "$P/fxdata" "$P/campgns"
for z in cat.zip firefly.zip; do
  if present "$UP/fxdata" "$z"; then
    echo "add-heroes-journey: the team's release data carries fxdata/$z; kept"
    continue
  fi
  case "$z" in cat.zip) sum="$CAT_SHA256" ;; *) sum="$FIREFLY_SHA256" ;; esac
  if matches "$P/fxdata/$z" "$sum"; then
    echo "add-heroes-journey: fxdata/$z already in the payload with the pinned checksum; kept"
    continue
  fi
  if ! fetch "$CS_URL/fxdata/$z" "$sum" "$work/$z"; then
    echo "::error::add-heroes-journey: could not download $CS_URL/fxdata/$z"
    exit 1
  fi
  cp -f "$work/$z" "$P/fxdata/$z"
  echo "add-heroes-journey: fxdata/$z ($(stat -c %s "$P/fxdata/$z") bytes)"
done

if present "$UP/campgns/hjourney/levels" map00001.dat; then
  echo "add-heroes-journey: the team's release data carries the campaign's maps; kept"
elif fetch "$HJ_URL" "$HJ_SHA256" "$work/hjourney.zip"; then
  unzip -q -o "$work/hjourney.zip" 'hjourney/*' -d "$work/x"
  cp -rf "$work/x/hjourney" "$P/campgns/"
  echo "add-heroes-journey: campgns/hjourney/ ($(find "$work/x/hjourney" -type f | wc -l) files)"
elif present "$P/campgns/hjourney/levels" map00001.dat; then
  echo "::warning::add-heroes-journey: could not download $HJ_URL; kept the campaign the payload already holds"
else
  echo "::error::add-heroes-journey: could not download $HJ_URL"
  exit 1
fi
