#pragma once
#include <cstdint>
#include <cstddef>
#include <cstdarg>
#include <cstdio>
using std::size_t;
#define SERIAL_8N1 0
static uint32_t now=0;
inline uint32_t millis(){return now;}
inline void delay(int){}
struct MockSerial {
  void begin(unsigned) {}
  int printf(const char*,...){return 0;}
  void print(const char*){}
  void println(const char*){}
};
static MockSerial Serial;
struct HardwareSerial { HardwareSerial(int){} void setRxBufferSize(int){} void begin(int,int,int,int){} int available(){return 0;} int read(){return -1;} };
