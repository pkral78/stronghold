#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
exec dosbox-x -conf stronghold.conf -c "STRONG.EXE"
