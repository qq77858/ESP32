#include "ProvisionRecord.h"
#include <cassert>
#include <iomanip>
#include <sstream>
#include <iostream>
using namespace wr::provisioning;
static std::string id(int n) {
  std::ostringstream s;
  s << std::hex << std::setfill('0') << std::setw(32) << n;
  return s.str();
}
static Record roundtrip(const Record& r) {
  std::string value;
  Record result;
  assert(encode(r,value));
  assert(decode(value,result));
  assert(result.password==r.password && result.receipts==r.receipts);
  return result;
}
int main(){
  Record r;
  assert(apply(r,id(1),"fixture-first") == ProvisionResult::Apply);
  r=roundtrip(r);
  assert(replacePassword(r,"changed |, password"));
  r=roundtrip(r);
  assert(apply(r,id(1),"fixture-first") == ProvisionResult::AlreadyApplied);
  assert(r.password=="changed |, password");
  assert(apply(r,id(2),"fixture-second") == ProvisionResult::Apply);
  r=roundtrip(r);
  assert(apply(r,id(1),"fixture-first") == ProvisionResult::AlreadyApplied);
  assert(r.password=="fixture-second");
  assert(apply(r,id(2),"other fixture") == ProvisionResult::AlreadyApplied);
  assert(r.password=="fixture-second");
  for(int n=3;n<=int(MAX_RECEIPTS);++n)
    assert(apply(r,id(n),"fixture-other") == ProvisionResult::Apply);
  r=roundtrip(r);
  assert(apply(r,id(17),"fixture-new") == ProvisionResult::ReceiptHistoryFull);
  assert(apply(r,id(1),"fixture-first") == ProvisionResult::AlreadyApplied);
  assert(r.password=="fixture-other");
  assert(!validPassword("short"));
  assert(validPassword(std::string(8,'x')));
  assert(validPassword(std::string(63,'x')));
  assert(!validPassword(std::string(64,'x')));
  assert(!validPassword("bad quote\"x"));
  assert(!validPassword("bad slash\\x"));
  assert(!validPassword("bad\nline"));
  assert(!validPassword(std::string("validxxx\0xx",11)));
  Record check;
  assert(apply(check,"not-an-id","fixture-pass") == ProvisionResult::Invalid);
  assert(apply(check,id(1),"short") == ProvisionResult::Invalid);
  assert(!decode("WRSEC1||fixture-pass",check));
  assert(!decode("WRSEC2|bad-id|fixture-pass",check));
  assert(!decode("WRSEC2|"+id(1)+","+id(1)+"|fixture-pass",check));
  assert(!decode("WRSEC2|"+id(1)+",|fixture-pass",check));
  assert(!decode("WRSEC2|"+id(1)+"|short",check));
  Record generic;
  generic.password="fixture-generic";
  generic=roundtrip(generic);
  assert(generic.receipts.empty());
  assert(apply(generic,id(1),"fixture-first") == ProvisionResult::Apply);
  std::cout<<"PASS: atomic record roundtrip, generic storage, replay after password change/new receipt, full history fail-closed, malformed record and password validation.\n";
}
