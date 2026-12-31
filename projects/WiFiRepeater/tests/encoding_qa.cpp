#include "WebEncoding.h"
#include <cassert>
#include <iostream>
using wr::PageEncoding;
using wr::selectPageEncoding;
int main() {
  using E=PageEncoding;
  struct Test { const char* text; E expected; };
  const Test cases[]={
    {nullptr,E::Identity},{"",E::Identity},{"identity",E::Identity},{"br, deflate",E::Identity},
    {"gzip",E::Gzip},{"GZIP, deflate, br",E::Gzip},{"\tgzip \t;q=1, identity;q=0",E::Gzip},
    {"gzip;q=0",E::Identity},{"gzip ; q=0.000, *;q=1",E::Identity},
    {"gzip;q=0, gzip;q=1",E::Identity},{"gzip;q=1, gzip;q=0",E::Identity},
    {"gzip;q=0, identity;q=0",E::NotAcceptable},{"gzip;q=0, *;q=0",E::NotAcceptable},
    {"*;q=0",E::NotAcceptable},{"identity;q=0, *;q=0",E::NotAcceptable},
    {"*;q=0, gzip;q=1",E::Gzip},{"*;q=1, gzip;q=0",E::Identity},
    {"*;q=0, identity;q=0.8",E::Identity},{"*;q=0.7",E::Identity},
    {"gzip;q=0.7, identity;q=0.4",E::Gzip},{"gzip;q=0.4, identity;q=0.7",E::Identity},
    {"gzip;q=0.8, identity;q=0.8",E::Gzip},{"gzip;q=0.8",E::Identity},
    {"gzip;q=0.001, identity;q=0",E::Gzip},{"gzip;q=0.000, identity;q=0",E::NotAcceptable},
    {"gzip;q=1.0001, identity;q=0",E::NotAcceptable},
    {"gzip;q=2, identity;q=0",E::NotAcceptable},
    {"gzip;q=1.1, identity;q=0",E::NotAcceptable},
    {"gzip;q=.5, identity;q=0",E::NotAcceptable},
    {"gzip;q=-0.3, identity;q=0",E::NotAcceptable},
    {"xgzip",E::Identity},{"gzipx",E::Identity},{"gzip;bad, identity;q=0",E::NotAcceptable},
    {"gzip;q=1;extra=1, identity;q=0",E::NotAcceptable},{" , gzip ,, ",E::Gzip},
    {"IDENTITY; Q=0, GZIP; q=1",E::Gzip}
  };
  unsigned n=0;
  for(const auto& t:cases) {
    if(selectPageEncoding(t.text)!=t.expected){
      std::cerr<<"Mismatch case "<<n<<"\n";return 1;
    }
    ++n;
  }
  std::cout<<"PASS: "<<n<<" strict encoding negotiation cases; gzip/identity preferences, explicit exclusion, duplicates, wildcards, malformed weights, case/whitespace, no false substring match\n";
}
