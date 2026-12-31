#include "OtaImageGate.h"
#include <cassert>
#include <cstdlib>
#include <iostream>
#include <fstream>
#include <iterator>
#include <vector>
#include <string>

using wr::OtaImageGate;
static bool parse(const std::vector<uint8_t>& data, size_t block = 1) {
  OtaImageGate gate;
  gate.reset(data.size());
  for (size_t i=0; i<data.size(); i+=block) {
    size_t n = std::min(block,data.size()-i);
    if (!gate.feed(data.data()+i,n)) return false;
  }
  return gate.complete();
}
static std::vector<uint8_t> readAll(const char* name) {
  std::ifstream file(name, std::ios::binary);
  if (!file) { std::cerr<<"Could not read "<<name<<"\n"; std::exit(2); }
  return std::vector<uint8_t>(std::istreambuf_iterator<char>(file), {});
}
static void failed(std::vector<uint8_t> bad) { assert(!parse(bad, 1200)); }

int main(int argc, char** argv) {
  if (argc != 3) {
    std::cerr<<"usage: ota_image_gate_test <known-good OTA.bin> <factory.bin>\n";
    return 2;
  }
  const auto app = readAll(argv[1]);
  const auto factory = readAll(argv[2]);
  assert(parse(app,1)); // Every byte boundary, including 36-byte app descriptor.
  assert(parse(app,1436));
  assert(parse(app,4096));
  assert(parse(app,app.size()));
  failed(factory);
  auto bad=app;
  bad[0]=0; failed(bad);
  bad=app; bad[1]=17; failed(bad);
  bad=app; bad[12]=0; failed(bad);
  bad=app; bad[23]=0; failed(bad);
  bad=app; bad[28]=bad[29]=bad[30]=bad[31]=255; failed(bad);
  bad=app; bad[32]=0; failed(bad);
  bad=app; bad[64]^=1; failed(bad); // payload corruption invalidates XOR.
  bad=app; bad[bad.size()-33]^=0xFF; failed(bad); // checksum byte
  bad=app; bad.pop_back(); failed(bad);
  bad=app; bad.push_back(0); failed(bad);
  bad.resize(OtaImageGate::MAX_SLOT+1); failed(bad);
  // Digest is intentionally opaque in this streaming structural parser.
  // Verifying its SHA256 from flashed data belongs to the SDK in Update.end.
  OtaImageGate shortUpload;
  shortUpload.reset(app.size());
  assert(shortUpload.feed(app.data(),app.size()-1));
  assert(!shortUpload.complete());
  assert(shortUpload.feed(app.data()+app.size()-1,1));
  assert(shortUpload.complete());
  assert(!shortUpload.feed(app.data(),1)); // Beyond declared size
  std::cout << "PASS: authentic application structure and exact stream boundaries; factory, malformed, wrong-chip, no-digest, corrupt-XOR, truncation, trailing, oversized, and duplicate-extra input rejected. On-device SDK SHA256 verification remains required.\n";
}
