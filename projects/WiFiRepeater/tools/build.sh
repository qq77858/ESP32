#!/usr/bin/env bash
# Isolated Arduino-ESP32 build for ESP32-S3 4 MB, original dual OTA partition layout.
# No upload to hardware, GitHub Actions, or network downloads occur here.
set -euo pipefail
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="${PROJECT_DIR:-$(cd "$SCRIPT_DIR/.." && pwd)}"
SKETCH="${SKETCH:-$PROJECT_DIR/source/WiFiRepeater}"
VERSION="${VERSION:-v1.0.0}"
CORE_VERSION=3.1.3
CLI_VERSION=1.1.1
ESPTOOL_PACKAGE=4.9.dev3
ESPTOOL_RUNTIME_VERSION=4.8.1
FQBN='esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,FlashSize=4M,FlashMode=dio,PSRAM=disabled,PartitionScheme=default,DebugLevel=none'
[[ "$VERSION" =~ ^v[0-9]+\.[0-9]+\.[0-9]+([.-][A-Za-z0-9.-]+)?$ ]] || { echo "Invalid VERSION" >&2; exit 1; }
CLI="${ARDUINO_CLI:-arduino-cli}"
CLI_CONFIG="${ARDUINO_CLI_CONFIG:-}"
if [[ -n "$CLI_CONFIG" ]]; then CLI_ARGS=(--config-file "$CLI_CONFIG"); else CLI_ARGS=(); fi
runcli() { "$CLI" "${CLI_ARGS[@]}" "$@"; }
core_data="${ARDUINO_DATA:-}"
if [[ -z "$core_data" ]]; then
  core_data="$(runcli config dump --format json | python3 -c 'import json,sys; print(json.load(sys.stdin)["config"]["directories"]["data"])')"
fi
core_dir="$core_data/packages/esp32/hardware/esp32/$CORE_VERSION"
esp="${ESPTOOL:-$core_data/packages/esp32/tools/esptool_py/$ESPTOOL_PACKAGE/esptool}"
base_dir="${BASELINE_DIR:-$PROJECT_DIR/../LD2410C/releases/v1.2.0}"
old_app="$base_dir/LD2410C-v1.2.0-OTA.bin"
old_factory="$base_dir/LD2410C-v1.2.0-factory.bin"
appstem="$(basename "$SKETCH").ino"
out="${OUT_DIR:-$PROJECT_DIR/releases/$VERSION}"
build_dir="${BUILD_DIR:-$(mktemp -d "${TMPDIR:-/tmp}/wifi-repeater-build.XXXXXX")}"
# Do not overwrite already issued release or build files.
if [[ -e "$out" ]]; then echo "OUT_DIR exists; choose a new directory: $out" >&2; exit 1; fi
[[ -f "$SKETCH/$appstem" ]] || { echo "Missing sketch: $SKETCH/$appstem" >&2; exit 1; }
python3 "$SCRIPT_DIR/generate-web-gzip.py" --source "$SKETCH/WebUi.cpp" --check
[[ -f "$old_app" && -f "$old_factory" && -f "$base_dir/SHA256SUMS.txt" ]] || { echo "Missing original reference images and checksums: $base_dir" >&2; exit 1; }
[[ -x "$esp" ]] || { echo "Pinned esptool executable absent: $esp" >&2; exit 1; }
[[ -f "$core_dir/tools/partitions/boot_app0.bin" ]] || { echo "Pinned Arduino core files are absent" >&2; exit 1; }
[[ "$(runcli version)" == *"Version: $CLI_VERSION "* ]] || { echo "Requires Arduino CLI $CLI_VERSION" >&2; exit 1; }
runcli core list | awk -v v="$CORE_VERSION" '$1=="esp32:esp32" && $2==v {ok=1} END{exit !ok}' || { echo "Requires Arduino ESP32 core $CORE_VERSION" >&2; exit 1; }
(cd "$base_dir"; sha256sum -c SHA256SUMS.txt)
mkdir -p "$build_dir"
if find "$build_dir" -mindepth 1 -print -quit | grep -q .; then echo "BUILD_DIR must be empty: $build_dir" >&2; exit 1; fi
mkdir -p "$(dirname "$out")"
stage="$(mktemp -d "$(dirname "$out")/.wifi-release.XXXXXX")"
cleanup(){
  rc=$?
  if ((rc!=0)); then
    cp -a "$stage" "$build_dir/failed-build-diagnostics" 2>/dev/null || true
    echo "Build failed; diagnostics: $build_dir/failed-build-diagnostics" >&2
  fi
  rm -rf -- "$stage";
}
trap cleanup EXIT
{
  echo "Build UTC: $(date -u +%FT%TZ)"
  runcli version
  runcli core list
  "$esp" version
  echo "FQBN: $FQBN"
  echo "Build directory: $build_dir"
  echo "Sketch sources SHA-256:"
  (cd "$SKETCH"; find . -maxdepth 1 -type f -print0 | sort -z | xargs -0 sha256sum)
} 2>&1 | tee "$stage/build-env.txt"
"$esp" version | grep -F "$ESPTOOL_RUNTIME_VERSION" >/dev/null || { echo "Requires pinned esptool package $ESPTOOL_PACKAGE, binary reporting $ESPTOOL_RUNTIME_VERSION" >&2; exit 1; }
sdk="$core_data/packages/esp32/tools/esp32-arduino-libs/idf-release_v5.3-489d7a2b-v1/esp32s3/dio_qspi/include/sdkconfig.h"
grep -E '^#define CONFIG_LWIP_IP_FORWARD 1$' "$sdk" >/dev/null
grep -E '^#define CONFIG_LWIP_IPV4_NAPT 1$' "$sdk" >/dev/null
grep -E '^#define CONFIG_LWIP_(IP_FORWARD|IPV4_NAPT) 1$' "$sdk" > "$stage/napt-config.txt"
(
  cd "$PROJECT_DIR"
  runcli compile --clean --build-path "$build_dir/work" --fqbn "$FQBN" --warnings all --jobs "${BUILD_JOBS:-2}" --output-dir "$build_dir" "$SKETCH"
) 2>&1 | tee "$stage/compile.log"
app="$build_dir/$appstem.bin"
boot="$build_dir/$appstem.bootloader.bin"
part="$build_dir/$appstem.partitions.bin"
bootapp="$core_dir/tools/partitions/boot_app0.bin"
for x in "$app" "$boot" "$part" "$bootapp"; do [[ -s "$x" ]] || { echo "Missing actual compiler output: $x" >&2; exit 1; }; done
python3 - "$old_app" "$old_factory" "$app" "$part" "$bootapp" <<'PY' | tee "$stage/layout-and-app-header.txt"
import pathlib,sys,struct,hashlib
old_app,old_factory,app,part,bootapp=map(lambda x:pathlib.Path(x).read_bytes(),sys.argv[1:])
assert old_factory[0x10000:0x10000+len(old_app)]==old_app, "Original factory app mismatch"
assert len(part)==0xc00, f"Unexpected partition table size: {len(part)}"
assert old_factory[0x8000:0x8c00]==part, "Original binary partition table differs; unsafe for OTA"
assert old_factory[0xe000:0xe000+len(bootapp)]==bootapp, "Boot_app0 contents differ from original; review update metadata compatibility"
assert 0<len(app)<=0x140000, f"OTA exceeds 1.25MiB: {len(app)}"
def header(b):
    assert len(b)>=24 and b[0]==0xe9 and b[1] in range(1,17)
    return dict(magic=b[0],segments=b[1],flash_mode=b[2],flash_size_speed=b[3],
                chip_id=struct.unpack_from("<H",b,12)[0], min_rev_legacy=b[14],
                min_rev=struct.unpack_from("<H",b,15)[0],
                max_rev=struct.unpack_from("<H",b,17)[0],hash_appended=b[23])
old,new=header(old_app),header(app)
for k in ("flash_mode","flash_size_speed","chip_id","hash_appended"):
    assert old[k]==new[k], f"Image header differs for {k}: {old[k]} vs {new[k]}"
assert new["chip_id"]==9 and new["hash_appended"]==1
assert new["min_rev"]<=old["min_rev"] and new["min_rev_legacy"]<=old["min_rev_legacy"], "Candidate narrows minimum chip revision"
assert new["max_rev"]>=old["max_rev"], "Candidate narrows maximum supported revision; physical chip rev review necessary"
assert hashlib.sha256(app[:-32]).digest()==app[-32:], "App image appended SHA-256 is invalid"
print("Original image header",old)
print("Candidate image header",new)
print("Original partition table exactly matches: SHA-256",hashlib.sha256(part).hexdigest())
print("Original boot_app0 contents exactly match")
print(f"OTA byte count: {len(app)} / {0x140000}, remaining {0x140000-len(app)}")
print("Static compatibility only; physical boot/OTA on original v1.2.0 not verified.")
PY
"$esp" --chip esp32s3 image_info "$app" | tee "$stage/app-image-info.txt"
grep -q 'Checksum:.*(valid)' "$stage/app-image-info.txt"
grep -q 'Validation Hash:.*(valid)' "$stage/app-image-info.txt"
"$esp" --chip esp32s3 image_info "$boot" | tee "$stage/bootloader-image-info.txt"
grep -q 'Checksum:.*(valid)' "$stage/bootloader-image-info.txt"
grep -q 'Validation Hash:.*(valid)' "$stage/bootloader-image-info.txt"
ota="WiFiRepeater-$VERSION-OTA.bin"
factory="WiFiRepeater-$VERSION-factory.bin"
cp "$app" "$stage/$ota"
"$esp" --chip esp32s3 merge_bin --flash_mode dio --flash_freq 80m --flash_size 4MB -o "$stage/$factory" \
  0x0 "$boot" 0x8000 "$part" 0xe000 "$bootapp" 0x10000 "$app" | tee "$stage/factory-merge.log"
python3 - "$stage/$factory" "$boot" "$part" "$bootapp" "$app" <<'PY'
import pathlib,sys
factory,*parts=map(lambda x:pathlib.Path(x).read_bytes(),sys.argv[1:])
assert len(factory)<=0x400000
for off,data in zip((0,0x8000,0xe000,0x10000),parts):
    assert factory[off:off+len(data)]==data, f"Merged image differs at {off:#x}"
print("Factory component ranges and final size verified")
PY
(cd "$stage"; sha256sum "$ota" "$factory" > SHA256SUMS.txt; sha256sum -c SHA256SUMS.txt)
mv -- "$stage" "$out"
trap - EXIT
echo "Build and static image validation complete: $out"
echo "Not hardware validated. Factory image is never an OTA upload candidate."
