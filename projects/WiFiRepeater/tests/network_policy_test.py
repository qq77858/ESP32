#!/usr/bin/env python3
"""Host verification of exact pure helper bodies extracted from the firmware.
Does not simulate WiFi driver events, DHCP, NAPT or actual NVS writes."""
from pathlib import Path
import subprocess, tempfile
p = Path(__file__).resolve().parent.parent / 'source/WiFiRepeater/WrNetwork.cpp'
s = p.read_text()
# Extract by balanced braces rather than duplicating the production logic.
def function(signature):
    i=s.index(signature); j=s.index('{', i); depth=0
    for k in range(j,len(s)):
        if s[k]=='{': depth+=1
        elif s[k]=='}':
            depth-=1
            if depth==0:return s[i:k+1]
    raise RuntimeError(signature)
code=r'''
#include <cstdint>
#include <cassert>
#include <array>
#include <cstdio>
struct IPAddress {
 std::array<uint8_t,4> a;
 IPAddress(uint8_t x,uint8_t y,uint8_t z,uint8_t w):a{{x,y,z,w}}{}
 uint8_t operator[](int i)const{return a[i];}
};
'''
code+='\n'.join(function(v) for v in ('static bool due(', 'static uint32_t ipnum(', 'static bool overlap(', 'static bool validMask('))
code+=r'''
int main(){
 const IPAddress p(192,168,4,1), m(255,255,255,0), broad(255,255,0,0), other(192,168,50,1);
 assert(validMask(m));assert(validMask(broad));assert(validMask(IPAddress(255,255,255,255)));
 assert(!validMask(IPAddress(0,0,0,0)));assert(!validMask(IPAddress(255,0,255,0)));
 assert(overlap(p,m,IPAddress(192,168,4,222),m));
 assert(!overlap(p,m,other,m));assert(overlap(p,m,other,broad));
 assert(overlap(IPAddress(10,0,0,1),IPAddress(255,0,0,0),IPAddress(10,77,77,1),m));
 assert(!overlap(p,m,IPAddress(192,168,5,1),m));
 assert(due(100,100));assert(due(101,100));assert(!due(99,100));
 assert(due(2,UINT32_MAX-2));assert(!due(UINT32_MAX-2,2));
 std::puts("PASS 15 network helper assertions: masks, overlap, asymmetric subnet and millis wrap; no WiFi driver tested");
}
'''
with tempfile.TemporaryDirectory() as td:
    src=Path(td)/'network_policy.cpp';exe=Path(td)/'network_policy'
    src.write_text(code)
    subprocess.run(['g++','-std=c++11','-Wall','-Wextra','-Werror','-pedantic',str(src),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
