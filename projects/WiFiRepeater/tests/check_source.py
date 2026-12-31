#!/usr/bin/env python3
"""WiFiRepeater independent static and binary checks; NEVER flashes a device.

Exit 0 with explicit NOT_RUN entries by default unless a check failed.
Use --require-artifacts and --require-source to enforce release prerequisites.
Self tests use synthetic non-runnable images and never count as ESP32 build tests.
"""
import argparse
import csv
import hashlib
import io
import json
import re
import struct
import sys
from pathlib import Path

FLASH_BYTES = 4 * 1024**2
OTA_SLOT_BYTES = 0x140000
BASELINE = [
    ("nvs", 1, 2, 0x9000, 0x5000, 0),
    ("otadata", 1, 0, 0xE000, 0x2000, 0),
    ("app0", 0, 0x10, 0x10000, OTA_SLOT_BYTES, 0),
    ("app1", 0, 0x11, 0x150000, OTA_SLOT_BYTES, 0),
    ("spiffs", 1, 0x82, 0x290000, 0x160000, 0),
    ("coredump", 1, 3, 0x3F0000, 0x10000, 0),
]

def require(test, msg):
    if not test:
        raise ValueError(msg)

def partition_bytes(blob):
    """Decode actual ESP-IDF partition table and verify MD5/end/alignment."""
    require(len(blob) >= 32 and len(blob) % 32 == 0, "invalid partition table length")
    require(len(blob) <= 0x1000, "partition table exceeds flash sector")
    rows = []
    saw_md5 = False
    for offset in range(0, len(blob), 32):
        rec = blob[offset:offset+32]
        if rec == b"\xff" * 32:
            require(blob[offset:] == b"\xff" * (len(blob)-offset), "data after table terminator")
            break
        if rec[:2] == b"\xeb\xeb":
            require(not saw_md5 and rec[2:16] == b"\xff" * 14, "bad partition MD5 marker")
            require(hashlib.md5(blob[:offset]).digest() == rec[16:], "partition MD5 mismatch")
            saw_md5 = True
            continue
        require(not saw_md5, "partition entry after MD5")
        magic, typ, subtype, address, size, label, flags = struct.unpack("<HBBII16sI", rec)
        require(magic == 0x50AA, "bad partition entry magic")
        name = label.split(b"\0", 1)[0].decode("ascii")
        require(size > 0 and address >= 0x9000 and address+size <= FLASH_BYTES, "partition out of flash")
        require(address % (0x10000 if typ == 0 else 0x1000) == 0 and size % 0x1000 == 0,
                "partition alignment incompatible")
        rows.append((name, typ, subtype, address, size, flags))
    require(saw_md5, "partition table does not contain valid MD5")
    require(rows == BASELINE, "partition layout differs from baseline")
    for a, b in zip(rows, rows[1:]):
        require(a[3] + a[4] <= b[3], "partition overlap")
    return {"entry_count":len(rows), "ota_slot_bytes":OTA_SLOT_BYTES, "partition_md5":"verified"}

def csv_baseline(blob):
    types = {"data":1, "app":0}
    subs = {(0,"ota_0"):0x10,(0,"ota_1"):0x11,(1,"ota"):0,(1,"nvs"):2,
            (1,"coredump"):3,(1,"spiffs"):0x82}
    out = []
    for row in csv.reader(io.StringIO(blob), skipinitialspace=True):
        if not row or not row[0].strip() or row[0].lstrip().startswith("#"):
            continue
        require(len(row)>=5, "partition CSV bad row")
        name, typ, sub, addr, size = map(str.strip,row[:5])
        typ = types[typ]
        flags = row[5].strip() if len(row)>5 else ""
        out.append((name,typ,subs[(typ,sub)],int(addr,0),int(size,0),int(flags or "0",0)))
    require(out==BASELINE, "partition CSV differs from baseline")
    return {"entries":len(out)}

def validate_image(blob, *, app=True, allow_tail=False):
    """ESP image header, chip, app desc, segment boundaries/checksum, optional
    appended SHA. Standard non-secure-boot ESP32-S3 only; not esptool replacement.
    """
    require(len(blob) >= (256 if app else 32), "truncated image")
    if app:
        require(len(blob) <= OTA_SLOT_BYTES or allow_tail, "application exceeds 1.25 MiB OTA slot")
    require(blob[0] == 0xE9, "not ESP image")
    require(struct.unpack_from("<H", blob, 12)[0] == 9, "not ESP32-S3 chip id")
    if app:
        require(blob[32:36] == b"\x32\x54\xcd\xab", "not an application image (factory/bootloader?)")
    segments=blob[1]
    require(1 <= segments <= 16, "invalid segment count")
    hash_appended=blob[23]
    require(hash_appended in (0,1), "invalid appended-hash flag")
    if app:
        require(hash_appended == 1, "application missing required appended SHA256")
    pos=24
    checksum=0xEF
    for i in range(segments):
        require(pos+8<=len(blob), "truncated segment header")
        address, size=struct.unpack_from("<II",blob,pos)
        pos+=8
        require(size<=len(blob)-pos, "truncated segment data")
        if app and i==0:
            require(size>=256, "first segment too short for app descriptor")
        for b in blob[pos:pos+size]:
            checksum ^= b
        pos+=size
    checkpos=((pos+16)//16)*16-1
    require(checkpos<len(blob), "truncated image checksum")
    require(blob[checkpos]==checksum, "image segment checksum mismatch")
    pos=checkpos+1
    if hash_appended:
        require(pos+32<=len(blob), "truncated appended SHA256")
        expected=hashlib.sha256(blob[:pos]).digest()
        require(expected==blob[pos:pos+32],"image appended SHA256 mismatch")
        pos+=32
    if app:
        require(pos<=OTA_SLOT_BYTES,"application image occupies more than OTA slot")
    if not allow_tail:
        require(pos==len(blob),"trailing data not accepted for standalone unsigned app image")
    return {"image_bytes":pos,"segments":segments,"chip":"esp32s3","checksum":"verified",
            "appended_sha256":"verified" if hash_appended else "not present"}

def validate_factory(blob, app):
    require(len(blob) <= FLASH_BYTES, "factory image exceeds 4 MiB")
    require(len(blob)>=0x10000+len(app), "factory file incomplete")
    # Bootloader must be a valid S3 image, not padded app masquerading as bootloader.
    boot=validate_image(blob[:0x8000],app=False,allow_tail=True)
    require(blob[32:36]!=b"\x32\x54\xcd\xab","app descriptor found at bootloader offset")
    part=partition_bytes(blob[0x8000:0x9000])
    require(blob[0xE000:0x10000]!=b"\xff"*0x2000, "OTA-data initial image missing")
    require(blob[0x10000:0x10000+len(app)]==app, "factory app differs from OTA artifact")
    return {"factory_bytes":len(blob),"bootloader":boot,"partitions":part,"app_offset":"0x10000"}

def source_contracts(root):
    files = sorted(p for p in root.rglob("*") if p.is_file() and
                   p.suffix.lower() in {".h",".hpp",".ino",".cpp",".c",".html",".js"} and
                   not any(part in {"build",".git","releases","test","tests"} for part in p.relative_to(root).parts))
    require(files,"no source files found")
    require(not any(p.name=="PrivateProvisioning.h" for p in files), "Refusing to inspect private provisioning source")
    text="\n".join(p.read_text(encoding="utf-8") for p in files)
    require(re.search(r"\bvoid\s+setup\s*\(",text), "setup() missing")
    require(re.search(r"\bvoid\s+loop\s*\(",text), "loop() missing")
    require(not re.search(r'^\s*#\s*include[^\n]*(?:LD2410|RadarBluetooth|RadarView)',text,re.I|re.M),
            "radar-specific include in independent project")
    require(re.search(r'["\']/api/ota["\']',text),"OTA endpoint missing")
    require("X-Firmware-Size" in text,"declared-size header missing")
    require("X-CSRF-Token" in text or "X-OTA-Token" in text,"anti-CSRF token header missing")
    require(re.search(r'\bUpdate\s*\.\s*begin\s*\(',text),"Update.begin missing")
    require(re.search(r'\bUpdate\s*\.\s*end\s*\(\s*(?:false\s*)?\)',text),
            "OTA must not use Update.end(true) to excuse incomplete upload")
    require(not re.search(r'\bUpdate\s*\.\s*end\s*\(\s*true\s*\)',text),"unsafe Update.end(true)")
    require("esp_ota_get_next_update_partition" in text,"inactive OTA slot check missing")
    require(re.search(r'\b(?:server|s|_server)\s*\.\s*authenticate\s*\(',text) or
            re.search(r'\bauthenticate\s*\(',text),"authentication primitive missing")
    require("WIFI_AP_STA" in text,"AP+STA mode missing")
    require("Preferences" in text,"NVS settings implementation missing")
    # Independent route wiring review: all current route handlers must begin
    # with auth/CSRF checks before reaching network/read calls. This is a
    # structural check tied to the current implementation, not HTTP integration.
    web = next((p.read_text() for p in files if p.name=="WebUi.cpp"), "")
    ota = next((p.read_text() for p in files if p.name=="Ota.cpp"), "")
    sec = next((p.read_text() for p in files if p.name=="Security.cpp"), "")
    require(web and ota and sec, "expected WebUi/Ota/Security modules missing")
    routes = list(re.finditer(r'server\.on\s*\(\s*"([^"]+)"\s*,\s*HTTP_(GET|POST)\s*,[^\n]*\{([^}]*?)(?=\n)', web))
    expected = {("GET","/"),("GET","/api/session"),("GET","/api/status"),("GET","/api/profiles"),
                ("GET","/api/scan"),("GET","/api/clients"),("POST","/api/profiles"),("POST","/api/profiles/connect"),("POST","/api/profiles/remove"),("POST","/api/ap"),("POST","/api/tx-power"),("POST","/api/admin-password")}
    found = {(m.group(2),m.group(1)) for m in routes}
    require(found == expected and len(routes)==len(expected), "unexpected/missing/duplicate registered management routes")
    for route in routes:
        method, path = route.group(2), route.group(1)
        tail = web[route.end():].lstrip()
        gate = "guardMutation(server,security,ota)" if method=="POST" or path=="/api/scan" else "security.require(server)"
        require(gate in tail.splitlines()[0], "missing leading route security gate: "+method+" "+path)
    require('security.require(server,true)' in web and 'ota.busy()' in web, "mutation guard contract missing")
    require('server.on("/api/ota", HTTP_POST' in ota, "OTA handler registration missing")
    require('security_->authorized(server)' in ota and 'security_->tokenValid(server)' in ota,
            "OTA upload initial auth+CSRF guard missing")
    require('security_->require(server, true)' in ota, "OTA finish mutation gate missing")
    require('bootloader_random_enable()' in sec and 'bootloader_random_disable()' in sec,
            "early-boot strong entropy source not enabled")
    # RC3 boundary markers: power ceiling uses driver API; account change
    # retains one-record provisioning model and re-auth gate. These do not
    # establish measured RF, regulatory compliance, or actual NVS persistence.
    require("esp_wifi_set_max_tx_power" in text and "esp_wifi_get_max_tx_power" in text,
            "radio max-power set/readback interface missing")
    require(not re.search(r'\besp_wifi_set_country(?:_code)?\s*\(',text),
            "country setting must not be modified by repeater")
    require(re.search(r'exactArgument\s*\(\s*server\s*,\s*"dbm"',web),
            "strict transmit-power mutation argument missing")
    require(re.search(r'exactArgument\s*\(\s*server\s*,\s*"current"',web)
            and re.search(r'exactArgument\s*\(\s*server\s*,\s*"replacement"',web),
            "strict current/replacement password arguments missing")
    require("admin_v2" in sec and "nvs_commit" in sec, "atomic admin record commit missing")
    # Presence checks do NOT prove every route authenticated or live NAT.
    markers = {"napt_api_mentioned":bool(re.search(r'ip_napt_enable|esp_netif_napt_enable|enableNAPT',text)),
               "napt_build_gate_mentioned":bool(re.search(r'IP_NAPT|CONFIG_LWIP_IPV4_NAPT',text)),
               "source_files":len(files),"management_routes_checked":len(found)}
    return markers

def case_fixture(app=True):
    # Synthetic image with no executable content. DO NOT use as firmware.
    h=bytearray(24)
    h[0]=0xE9
    h[1]=1
    h[12]=9
    h[23]=1
    body=bytearray(256)
    if app:
        body[:4]=b"\x32\x54\xcd\xab"
    image=bytes(h)+struct.pack("<II",0x3c000020,len(body))+bytes(body)
    checksum=0xef
    for b in body: checksum^=b
    image += b"\0"*((15-len(image)%16)%16) + bytes([checksum])
    return image + hashlib.sha256(image).digest()

def partition_fixture():
    b=b"".join(struct.pack("<HBBII16sI",0x50AA,t,s,off,z,n.encode(),flags)
               for (n,t,s,off,z,flags) in BASELINE)
    b+=b"\xeb\xeb"+b"\xff"*14+hashlib.md5(b).digest()
    return b.ljust(0x1000,b"\xff")

def selftest():
    def reject(fn, description):
        try:
            fn()
        except ValueError:
            return
        raise ValueError("negative fixture accepted: "+description)
    app=case_fixture()
    part=partition_fixture()
    validate_image(app)
    partition_bytes(part)
    boot=case_fixture(False)
    factory=bytearray(b"\xff"*(0x10000+len(app)))
    factory[:len(boot)]=boot
    factory[0x8000:0x9000]=part
    # Synthetic OTA selector sentinel to exercise nonempty region check.
    # Not an ESP-IDF-valid selection record; selftest checks layout only.
    factory[0xE000]=1
    factory[0x10000:]=app
    validate_factory(bytes(factory),app)
    bad=bytearray(app);bad[12]=0
    reject(lambda:validate_image(bytes(bad)),"wrong chip")
    reject(lambda:validate_image(app+b"\xff"*OTA_SLOT_BYTES),"oversized")
    reject(lambda:validate_image(app[:100]),"truncated")
    reject(lambda:validate_image(boot),"bootloader supplied for app")
    bad=bytearray(app);bad[80]^=1
    reject(lambda:validate_image(bytes(bad)),"corrupt segment")
    bad=bytearray(app);bad[23]=0
    reject(lambda:validate_image(bytes(bad)),"application missing digest flag")
    bad=bytearray(app);bad[-1]^=1
    reject(lambda:validate_image(bytes(bad)),"corrupt appended SHA")
    reject(lambda:validate_image(app+b"\x00"),"unexpected app trailing byte")
    bad=bytearray(part);bad[8]^=1
    reject(lambda:partition_bytes(bytes(bad)),"corrupt partition")
    bad=bytearray(factory);bad[0x10000+60]^=1
    reject(lambda:validate_factory(bytes(bad), app),"factory APP mismatch")
    return {"synthetic_positive":3,"synthetic_negative":10,
            "scope":"host parser self-tests only; no firmware executable/tested"}

def main():
    p=argparse.ArgumentParser()
    p.add_argument("--source",type=Path)
    p.add_argument("--csv",type=Path)
    p.add_argument("--partitions",type=Path)
    p.add_argument("--ota",type=Path)
    p.add_argument("--factory",type=Path)
    p.add_argument("--require-artifacts",action="store_true")
    p.add_argument("--require-source",action="store_true")
    a=p.parse_args()
    results=[]
    def run(name, fn=None, required=False):
        if fn is None:
            results.append({"check":name,"status":"NOT_RUN","reason":"input absent","required":required})
            return
        try: results.append({"check":name,"status":"PASS","details":fn()})
        except (ValueError,KeyError,TypeError,OSError,struct.error) as err:
            results.append({"check":name,"status":"FAIL","reason":str(err)})
    run("synthetic_parser_selftest",selftest)
    run("static_source_contracts",lambda:source_contracts(a.source) if a.source else {},required=a.require_source) if a.source else run("static_source_contracts",required=a.require_source)
    run("baseline_partition_csv", (lambda:csv_baseline(a.csv.read_text())) if a.csv else None)
    run("actual_partition_binary",(lambda:partition_bytes(a.partitions.read_bytes())) if a.partitions else None, a.require_artifacts)
    run("actual_ota_image", (lambda:validate_image(a.ota.read_bytes())) if a.ota else None,a.require_artifacts)
    run("actual_factory_layout",(lambda:validate_factory(a.factory.read_bytes(),a.ota.read_bytes())) if a.factory and a.ota else None,a.require_artifacts)
    results+= [{"check":name,"status":"NOT_RUN","reason":reason} for name,reason in [
        ("native_esp32_compile","run the actual Arduino CLI build and retain compiler logs separately"),
        ("esp32_wifi_napt","requires physical ESP32-S3 plus controlled AP/client"),
        ("esp32_web_ota","requires controlled device and power-cycle tests"),
        ("browser_rendering","requires actual firmware UI/browser test"),
    ]]
    failed=any(x["status"]=="FAIL" or (x["status"]=="NOT_RUN" and x.get("required")) for x in results)
    print(json.dumps({"status":"FAILED" if failed else "CHECKS_PASSED_WITH_EXPLICIT_UNTESTED_SCOPE",
                      "checks":results},indent=2,ensure_ascii=False))
    return int(failed)
if __name__=="__main__":
    sys.exit(main())
