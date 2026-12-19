#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
python3 - "$tmp" <<'PY'
from pathlib import Path
import sys
s=Path('../source/LD2410C_OTA_120/LD2410C_OTA_120.ino').read_text().split('static const char* VERSION')[0]
s='\n'.join(l for l in s.splitlines() if not l.startswith('#include') or l in ['#include <Arduino.h>','#include <string.h>','#include "RadarBluetooth.h"'])
Path(sys.argv[1], 'bt_parser.h').write_text(s)
PY
g++ -std=c++11 -Wall -Wextra -Ihost -I"$tmp" -I../source/LD2410C_OTA_120 host/test_bt_stream.cpp -o "$tmp/test"
"$tmp/test"
