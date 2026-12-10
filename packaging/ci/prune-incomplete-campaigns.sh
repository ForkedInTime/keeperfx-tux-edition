#!/bin/bash
# A campaign whose first map is not in the payload is not offered: its .cfg goes.
#
# The team adds some campaigns' maps, land views and movies to its own package by
# hand, while the campaign's .cfg and scripts are in the repository: Heroes'
# Journey (#5633) is the first, and no repository carries its maps. This repo's
# campgns/ overlay brings the .cfg into the payload all the same, and the engine
# lists every campgns/*.cfg it finds, so without this the campaign menu would offer
# a campaign that fails the moment a player picks it.
#
# Fail-safe: a .cfg whose LEVELS_LOCATION or first SINGLE_LEVELS entry this cannot
# read is left alone. Only a first map that is plainly absent prunes, matched
# without regard to case (several campaigns ship MAP00001.dat).
#
# Usage: packaging/ci/prune-incomplete-campaigns.sh <payload-dir>
set -eu

P="${1:?usage: prune-incomplete-campaigns.sh <payload-dir>}"
[ -d "$P/campgns" ] || exit 0

pruned=0
for cfg in "$P"/campgns/*.cfg; do
  [ -f "$cfg" ] || continue
  loc=$(grep -m1 -iE '^[[:space:]]*LEVELS_LOCATION[[:space:]]*=' "$cfg" | sed 's/^[^=]*=[[:space:]]*//' | tr -d '\r' | sed 's/[[:space:]]*$//')
  first=$(grep -m1 -iE '^[[:space:]]*SINGLE_LEVELS[[:space:]]*=' "$cfg" | sed 's/^[^=]*=[[:space:]]*//' | tr -d '\r' | awk '{print $1}')
  case "$first" in ''|*[!0-9]*) continue ;; esac
  [ -n "$loc" ] || continue
  case "$loc" in /*|*..*) continue ;; esac
  map=$(printf 'map%05d.dat' "$((10#$first))")
  if [ -z "$(find -L "$P/$loc" -maxdepth 1 -iname "$map" -print -quit 2>/dev/null)" ]; then
    echo "::warning::prune-incomplete-campaigns: $(basename "$cfg") has no $loc/$map in the payload; the campaign is not offered"
    rm -f "$cfg"
    pruned=$((pruned + 1))
  fi
done
echo "prune-incomplete-campaigns: $pruned campaign(s) without their maps not offered"
