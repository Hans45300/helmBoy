#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(cd -- "$SCRIPT_DIR/.." && pwd)"

printf 'Starting coding session...\n'

printf 'Updating Main Repository...\n'
git -C "$PROJECT_ROOT" fetch
git -C "$PROJECT_ROOT" pull

if [ -f "$PROJECT_ROOT/.gitmodules" ]; then
  printf 'Syncing and updating submodules to latest remote commits...\n'
  git -C "$PROJECT_ROOT" submodule sync --recursive
  git -C "$PROJECT_ROOT" submodule update --init --recursive --remote
fi

printf 'Done!\n'
