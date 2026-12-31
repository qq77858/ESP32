#!/usr/bin/env bash
# Native Linux x86_64, project-isolated toolchain, direct official HTTPS downloads.
# All executable archives are pinned to SHA-256 from official Arduino/Espressif indexes/releases.
# Requires curl, tar, sha256sum, Python3; no sudo, package-manager installs or hardware changes.
set -euo pipefail
[[ "$(uname -s)" == Linux && "$(uname -m)" == x86_64 ]] || { echo "This lockfile supports Linux x86_64 only" >&2; exit 1; }
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
root="${TOOLCHAIN_ROOT:-$PWD/.wifi-toolchain}"
mkdir -p "$root"/{bin,data,downloads/packages,user,cache}
root="$(cd "$root" && pwd)"
lock="$here/toolchain-assets-linux-x64.tsv"
while IFS=$'\t' read -r file url sha; do
  [[ "$file" =~ ^[A-Za-z0-9._-]+$ && "$url" =~ ^https:// && "$sha" =~ ^[a-f0-9]{64}$ ]] || { echo "Invalid lock entry" >&2; exit 1; }
  dest="$root/downloads/packages/$file"
  if [[ ! -f "$dest" ]] || ! echo "$sha  $dest" | sha256sum -c --quiet; then
    curl -fLsS --retry 1 --max-time "${DOWNLOAD_TIMEOUT:-600}" "$url" -o "$dest.part"
    echo "$sha  $dest.part" | sha256sum -c
    mv -- "$dest.part" "$dest"
  fi
done <"$lock"
tar -xzf "$root/downloads/packages/arduino-cli_1.1.1_Linux_64bit.tar.gz" -C "$root/bin" arduino-cli
cat > "$root/arduino-cli.yaml" <<YAML
board_manager:
  additional_urls:
    - https://espressif.github.io/arduino-esp32/package_esp32_index.json
directories:
  data: $root/data
  downloads: $root/downloads
  user: $root/user
build_cache:
  path: $root/cache
YAML
# Standard public board metadata is refreshed over HTTPS; only lockfile asset
# bytes above are used for installation of the target platform.
curl -fLsS --max-time 120 https://espressif.github.io/arduino-esp32/package_esp32_index.json -o "$root/data/package_esp32_index.json"
curl -fLsS --max-time 120 https://downloads.arduino.cc/packages/package_index.tar.bz2 -o "$root/data/package_index.tar.bz2"
curl -fLsS --max-time 120 https://downloads.arduino.cc/libraries/library_index.tar.bz2 -o "$root/data/library_index.tar.bz2"
tar -xjf "$root/data/package_index.tar.bz2" -C "$root/data"
tar -xjf "$root/data/library_index.tar.bz2" -C "$root/data"
# Validate lock matches current package index for all target-platform archives;
# if the upstream changes any asset descriptor or adds dependencies, fail closed.
python3 - "$root" "$lock" <<'PY'
import json,sys,pathlib
root=pathlib.Path(sys.argv[1]); lock=pathlib.Path(sys.argv[2])
assets={f:(url,sha) for f,url,sha in (x.split('\t') for x in lock.read_text().splitlines())}
indexed=[]
for p in ('package_esp32_index.json','package_index.json'):
    indexed+=json.loads((root/'data'/p).read_text())['packages']
pkgs={p['name']:p for p in indexed}
platform=next(p for p in pkgs['esp32']['platforms'] if p['version']=='3.1.3')
def confirm(x):
    assert assets[x['archiveFileName']]==(x['url'],x['checksum'].split(':')[1]), ("Lock mismatch",x['archiveFileName'])
confirm(platform)
for d in platform['toolsDependencies']:
    t=next(x for x in pkgs[d['packager']]['tools'] if x['name']==d['name'] and x['version']==d['version'])
    s=next((x for x in t['systems'] if x['host']=='x86_64-pc-linux-gnu'),None) or next(x for x in t['systems'] if x['host']=='x86_64-linux-gnu')
    confirm(s)
print('Official platform index matches locked archives')
PY
"$root/bin/arduino-cli" --config-file "$root/arduino-cli.yaml" core install esp32:esp32@3.1.3
"$root/bin/arduino-cli" --config-file "$root/arduino-cli.yaml" core list
printf 'Set ARDUINO_CLI=%q\nARDUINO_CLI_CONFIG=%q\nARDUINO_DATA=%q\n' "$root/bin/arduino-cli" "$root/arduino-cli.yaml" "$root/data"
