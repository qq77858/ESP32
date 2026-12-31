#pragma once
// Host-only stub modelling the actual ROM raw-DEFLATE interface via zlib.
// Does not test ESP32 memory pressure or ROM implementation.
#include <stddef.h>
#include <stdint.h>
#include <zlib.h>
typedef int tinfl_status;
constexpr tinfl_status TINFL_STATUS_DONE=0;
constexpr tinfl_status TINFL_STATUS_FAILED=-1;
constexpr unsigned TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF=4;
struct tinfl_decompressor { unsigned init; };
#define tinfl_init(r) do{(r)->init=1;}while(0)
extern bool hostInflaterFail;
inline tinfl_status tinfl_decompress(tinfl_decompressor* r, const uint8_t* src, size_t* src_len,
                                     uint8_t*, uint8_t* dst, size_t* dst_len, unsigned flags) {
  if(hostInflaterFail||r->init!=1||flags!=TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF)return TINFL_STATUS_FAILED;
  z_stream z{};
  if(inflateInit2(&z,-15)!=Z_OK)return TINFL_STATUS_FAILED;
  z.next_in=const_cast<Bytef*>(src);z.avail_in=static_cast<uInt>(*src_len);
  z.next_out=dst;z.avail_out=static_cast<uInt>(*dst_len);
  const int rc=inflate(&z,Z_FINISH);
  *src_len=z.total_in;*dst_len=z.total_out;
  inflateEnd(&z);
  return rc==Z_STREAM_END?TINFL_STATUS_DONE:TINFL_STATUS_FAILED;
}
