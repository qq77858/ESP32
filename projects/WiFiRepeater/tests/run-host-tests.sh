#!/usr/bin/env bash
set -euo pipefail
project="$(cd "$(dirname "$0")/.." && pwd)"
base="${BASELINE_DIR:-$project/../LD2410C/releases/v1.2.0}"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
source="$project/source/WiFiRepeater"
g++ -std=c++11 -Wall -Wextra -Werror -pedantic -I "$source" "$project/tests/ota_image_gate_test.cpp" -o "$work/ota-test"
"$work/ota-test" "$base/LD2410C-v1.2.0-OTA.bin" "$base/LD2410C-v1.2.0-factory.bin"
# Only the controller is compiled here against designated host test doubles.
cp "$source/WebUi.h" "$source/WebUi.cpp" "$source/WebEncoding.h" "$source/WebPageGzip.h" "$work/"
g++ -std=c++11 -Wall -Wextra -Werror -I"$project/tests/web/stubs" -I"$work" "$work/WebUi.cpp" "$project/tests/web/routes_test.cpp" -o "$work/web-routes-test" -lz
"$work/web-routes-test"
node "$project/tests/web/ui_test.cjs"
# Provisioning policy uses fake fixture passwords only; records remain JSON-safe.
g++ -std=c++11 -Wall -Wextra -Werror -pedantic -I "$source" "$project/tests/provision_record_test.cpp" -o "$work/provision-record-test"
"$work/provision-record-test"
# RC3 actual Security.cpp with updated Wi-Fi, NVS, RNG and WebServer doubles.
g++ -std=c++11 -Wall -Wextra -Werror -pedantic -I"$project/tests/rc3-security/host-stubs" -I"$source" "$source/Security.cpp" "$project/tests/rc3-security/security_change_test.cpp" -o "$work/security-generic-test"
"$work/security-generic-test"
g++ -std=c++11 -Wall -Wextra -Werror -pedantic -I"$project/tests/rc3-security/host-stubs" -I"$source" '-DWR_INITIAL_ADMIN_PASSWORD="fixture-private"' '-DWR_PROVISION_ID="aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"' "$source/Security.cpp" "$project/tests/rc3-security/security_change_test.cpp" -o "$work/security-fixture-test"
"$work/security-fixture-test"
g++ -std=c++11 -Wall -Wextra -Werror -I"$project/tests/rc3-security-independent/mock" -I"$source" "$source/Security.cpp" "$project/tests/rc3-security-independent/security_change_test.cpp" -o "$work/independent-security-generic"
"$work/independent-security-generic"
g++ -std=c++11 -Wall -Wextra -Werror -I"$project/tests/rc3-security-independent/mock" -I"$source" '-DWR_INITIAL_ADMIN_PASSWORD="fixture-one-time"' '-DWR_PROVISION_ID="f123456789abcdef0000000000000000"' "$source/Security.cpp" "$project/tests/rc3-security-independent/security_change_test.cpp" -o "$work/independent-security-fixture"
"$work/independent-security-fixture"
g++ -std=c++11 -Wall -Wextra -Werror -pedantic -I"$source" "$project/tests/tx_power_policy_test.cpp" -o "$work/tx-power-test"
"$work/tx-power-test"
g++ -std=c++11 -Wall -Wextra -Werror -pedantic -I "$source" "$project/tests/reconnect_policy_test.cpp" -o "$work/reconnect-policy-test"
"$work/reconnect-policy-test"
