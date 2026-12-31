#!/usr/bin/env python3
"""Verify RC3 WebUi gzip transport preserves the exact UI and non-UI behavior.
Run on public/generic sources only. No device, no flashing, no secrets.
"""
import argparse
import hashlib
import json
import re
import shutil
import subprocess
import tempfile
import zlib
from pathlib import Path

BASE_COMMIT="0907b8f6de49bbfb16f9f9008312f20b5455cf88"
PAGE_SHA="a7bbccb26bbcf62d49fa266606aa805ea092e9027f50b96cd8d2239d6c79ce74"
PAGE_SIZE=35611
SUFFIX_SHA="c133c20088ea650124edf4260b3034d84e772528d0933e7ea8f705d2778d92ae"
INVARIANTS={
 "Security.cpp":"82916aa5bdee254cdb521220f2bb3e7189d4b26c9a4c09a64e207ecef549b90e",
 "Security.h":"f1fe35d8ae6c42525ea3eb4175aa684238c6c59b048907a27f5ee2f6f9426c3f",
 "ProvisionRecord.h":"693a14d9aa19b2f84ddeb14ef6d4eee0d828ae48bd916feefbf3a290bbca0df4",
 "Ota.cpp":"6ceee436e0e6f8320ccd189ae946d9f72753775d3f0cabce85c135fa0546efd0",
 "Ota.h":"cda9e3a3b963ff962ad1747441194bdc9be7c6d3a5d3e4e9d9c93f8aaedc0cfb",
 "OtaImageGate.h":"0a0bd5aa6d08bc9d414352468ba5fb7c87f05fdae417a9e84179697207c2c877",
 "WrNetwork.cpp":"9c1736d83a783fa2d184a2441e0511c592f778e5cd533b33ada3898b4e465c01",
 "WrNetwork.h":"a6b67498d69d74e1cea1e522f2d4ad46d83ee5f63e3ecccd0e0c813ad0543fe1",
 "TxPowerPolicy.h":"0806b6460051a6b6e9d6dd6881b07d500fec5a96e8ededd8ad58894b5db754d1",
 "WebUi.h":"45c66b54c677c9e6f59f1ddf9b8bd46ae0e8c3e10e1160b7a8117e73e1ee0000",
}
def sha(data): return hashlib.sha256(data).hexdigest()
def require(condition, message):
    if not condition: raise ValueError(message)
def public_path(p):
    if any(x.lower()=="privateprovisioning.h" for x in p.parts):
        raise ValueError("Private provisioning file refused")
    if p.is_dir():
        require(not any(x.name.lower()=="privateprovisioning.h" for x in p.rglob("*")),
                "Private provisioning directory refused")
def gzip_bytes(path, array=None):
    public_path(path)
    b=path.read_bytes()
    if b.startswith(b"\x1f\x8b"): return b
    text=b.decode("ascii")
    # Accept a static byte array represented as comma-delimited hexadecimal/decimal.
    # No C++ evaluation, no arbitrary macros. Caller may specify identifier.
    name=r"[A-Za-z_]\w*" if array is None else re.escape(array)
    matches=re.finditer(r"\b("+name+r")\s*\[[^\]]*\][^=;{}]*=\s*\{([^{}]*)\}\s*;", text)
    candidates=[]
    for m in matches:
        body=m.group(2)
        body=re.sub(r"/\*.*?\*/","",body,flags=re.S)
        body=re.sub(r"//[^\n]*","",body)
        tokens=[x.strip() for x in body.split(",") if x.strip()]
        if not tokens or any(not re.fullmatch(r"0[xX][0-9A-Fa-f]{1,2}|[0-9]{1,3}",x) for x in tokens):continue
        try: candidate=bytes(int(x,16) if x.lower().startswith("0x") else int(x) for x in tokens)
        except ValueError:continue
        if candidate.startswith(b"\x1f\x8b"):candidates.append((m.group(1),candidate))
    require(len(candidates)==1, f"Expected exactly one gzip byte array, found {len(candidates)}; provide --array if needed")
    return candidates[0][1]
def decode(g):
    dec=zlib.decompressobj(16+zlib.MAX_WBITS)
    out=dec.decompress(g)
    out+=dec.flush()
    require(dec.eof and not dec.unused_data and not dec.unconsumed_tail,"Invalid gzip or trailing data/member")
    require(len(out)==PAGE_SIZE and sha(out)==PAGE_SHA,"Inflated page changed relative to RC3 baseline")
    out.decode("utf-8",errors="strict")
    return out
def static_check(root):
    public_path(root)
    # Check exact unchanged source for network, security and OTA routines.
    mismatches=[n for n,h in INVARIANTS.items() if not(root/n).is_file() or sha((root/n).read_bytes())!=h]
    require(not mismatches,"Unexplained non-UI source changes: "+", ".join(mismatches))
    text=(root/"WebUi.cpp").read_bytes()
    start=text.find(b'    server.on("/api/session",')
    require(start>=0 and sha(text[start:])==SUFFIX_SHA,
            "Management routes after root page changed; review explicitly")
    before=text[:start].decode("utf-8")
    require('server.on("/"' in before and 'security.require(server)' in before,
            "Root auth guard not found")
    require("text/html; charset=utf-8" in before,"Root UTF-8 content type not found")
    require("Cache-Control" in before and "no-store" in before,"Root no-store header not found")
    # These are presence checks, not a substitute for route integration tests.
    require("Content-Encoding" in before and "gzip" in before,"Gzip header declaration missing")
    require("send_P" in before,"Review binary-safe route send implementation")
    raw_literals=list(re.finditer(rb'R"WEB\((.*?)\)WEB"',text,flags=re.S))
    if raw_literals:
        require(len(raw_literals)==1,"More than one raw UI literal present")
        canonical = re.search(rb'^#if[ \t]+0[ \t]*\r?\nconst char PAGE\[\] PROGMEM = R"WEB\((.*?)\)WEB";[ \t]*\r?\n#endif[ \t]*\r?\n',text,flags=re.M|re.S)
        require(canonical is not None,"Raw canonical PAGE must be wholly contained in direct #if 0 / #endif block")
        require(len(canonical.group(1))==PAGE_SIZE and sha(canonical.group(1))==PAGE_SHA,
                "Inactive canonical literal is not exact RC3 baseline")
        active=text[:canonical.start()]+text[canonical.end():]
        require(b'R"WEB(' not in active and not re.search(rb'\bPAGE\b',active),"Raw PAGE still referenced outside disabled block")
    return {"unchanged_non_UI_files":len(INVARIANTS),"non_root_route_suffix_identical":True,
            "raw_literal_only_in_disabled_canonical_block":bool(raw_literals),
            "root_auth_header_markers":"present, route behavior requires host test"}
def test_ui(raw,script):
    public_path(script)
    node=shutil.which("node")
    require(node,"Node unavailable; existing UI VM tests cannot run")
    with tempfile.TemporaryDirectory(prefix="wr-gzip-qa-") as rawdir:
        tmp=Path(rawdir)
        (tmp/"source/WiFiRepeater").mkdir(parents=True)
        (tmp/"tests/web").mkdir(parents=True)
        (tmp/"source/WiFiRepeater/WebUi.cpp").write_bytes(b'const char PAGE[] = R"WEB('+raw+b')WEB";')
        target=tmp/"tests/web/ui_test.cjs"
        shutil.copyfile(script,target)
        proc=subprocess.run([node,str(target)],capture_output=True,text=True)
        require(proc.returncode==0,"RC3 UI VM regression failed: "+proc.stderr[-600:])
        return {"exit_code":proc.returncode,"scope":"existing RC3 VM mock browser tests on exact decompressed gzip page","result":proc.stdout.strip()}
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--asset",required=True,type=Path,help="Generated .gz or C++ header with gzip array")
    p.add_argument("--array",help="Explicit gzip array identifier if necessary")
    p.add_argument("--source-dir",type=Path,help="Public firmware source directory for static invariants")
    p.add_argument("--ui-test",type=Path,help="Original RC3 UI VM test script; test on inflated page")
    opts=p.parse_args()
    checks=[]
    try:
        g=gzip_bytes(opts.asset,opts.array)
        raw=decode(g)
        checks.append({"check":"gzip_exact_byte_equivalence","status":"PASS","details":{
          "baseline_commit":BASE_COMMIT,"raw_bytes":len(raw),"raw_sha256":sha(raw),
          "gzip_bytes":len(g),"gzip_sha256":sha(g),"static_asset_saved_bytes":len(raw)-len(g),
          "compression_percent":round(100*(1-len(g)/len(raw)),2),
          "scope":"static asset bytes only, not whole firmware"} })
        if opts.source_dir:
            checks.append({"check":"generic_source_invariants","status":"PASS","details":static_check(opts.source_dir)})
        else: checks.append({"check":"generic_source_invariants","status":"NOT_RUN","reason":"source dir not supplied"})
        if opts.ui_test:
            checks.append({"check":"inflated_RC3_VM","status":"PASS","details":test_ui(raw,opts.ui_test)})
        else: checks.append({"check":"inflated_RC3_VM","status":"NOT_RUN","reason":"test script not supplied"})
    except (ValueError,OSError,UnicodeError,zlib.error) as err:
        checks.append({"status":"FAIL","reason":str(err)})
    checks.extend([
      {"check":"actual_authenticated_http_route_and_negotiation","status":"NOT_RUN","reason":"run host route test and observe real ESP32/browser requests"},
      {"check":"actual_firmware_size_and_partition","status":"NOT_RUN","reason":"run native Arduino build and actual binary image checks"},
      {"check":"device_OTA_and_live_NAPT","status":"NOT_RUN","reason":"physical device required"}
    ])
    failed=any(x.get("status")=="FAIL" for x in checks)
    print(json.dumps({"status":"FAIL" if failed else "CHECKS_PASSED_WITH_EXPLICIT_UNTESTED_SCOPE","checks":checks},ensure_ascii=False,indent=2))
    return int(failed)
if __name__=="__main__":
    raise SystemExit(main())
