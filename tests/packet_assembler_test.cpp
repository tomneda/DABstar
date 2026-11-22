#include "packet_assembler.h"

#include <cstdio>
#include <vector>

namespace
{
constexpr u8 cIntermediate = 0b00;
constexpr u8 cLast = 0b01;
constexpr u8 cFirst = 0b10;
constexpr u8 cSingle = 0b11;

bool check(const char* const iName, const bool iCondition)
{
  if (!iCondition)
  {
    std::fprintf(stderr, "FAILED: %s\n", iName);
  }
  return iCondition;
}

void add_bits(std::vector<u8>& ioBits, const u32 iValue, const i32 iNumBits)
{
  for (i32 i = iNumBits - 1; i >= 0; --i)
  {
    ioBits.push_back((iValue >> i) & 1);
  }
}

// creates a packet of 24 bytes (one bit per byte), the CRC is not checked by the assembler, so it is left zero
std::vector<u8> packet(const u8 iContinuityIndex, const u8 iFirstLast, const std::vector<u8>& iPayloadBytes)
{
  constexpr i32 cPacketBytes = 24;
  std::vector<u8> bits;
  add_bits(bits, 0, 2);                       // packet length (24 bytes)
  add_bits(bits, iContinuityIndex, 2);
  add_bits(bits, iFirstLast, 2);
  add_bits(bits, 42, 10);                     // address
  add_bits(bits, 0, 1);                       // command
  add_bits(bits, (u32)iPayloadBytes.size(), 7);
  for (const u8 b : iPayloadBytes)
  {
    add_bits(bits, b, 8);
  }
  bits.resize(cPacketBytes * 8, 0);           // padding and CRC
  return bits;
}

std::vector<u8> bits_of(const std::vector<u8>& iBytes)
{
  std::vector<u8> bits;
  for (const u8 b : iBytes)
  {
    add_bits(bits, b, 8);
  }
  return bits;
}

bool test_assemble_series()
{
  bool ok = true;
  PacketAssembler pa;
  PacketAssembler::SResult r = pa.add_packet(packet(1, cFirst, { 0x11, 0x22 }));
  ok &= check("series: first packet without mismatch", !r.continuityMismatch && !r.dataGroupComplete);
  r = pa.add_packet(packet(2, cIntermediate, { 0x33 }));
  ok &= check("series: intermediate packet", !r.continuityMismatch && !r.dataGroupComplete);
  r = pa.add_packet(packet(3, cLast, { 0x44 }));
  ok &= check("series: last packet completes", !r.continuityMismatch && r.dataGroupComplete);
  ok &= check("series: data group content", pa.get_data_group() == bits_of({ 0x11, 0x22, 0x33, 0x44 }));
  r = pa.add_packet(packet(0, cSingle, { 0x55 }));
  ok &= check("series: index wraps around", !r.continuityMismatch && r.dataGroupComplete);
  ok &= check("series: single packet content", pa.get_data_group() == bits_of({ 0x55 }));
  return ok;
}

bool test_resync_after_lost_packet()
{
  bool ok = true;
  PacketAssembler pa;
  pa.add_packet(packet(0, cFirst, { 0x11 }));
  pa.add_packet(packet(1, cIntermediate, { 0x22 }));
  // packet with index 2 is lost
  PacketAssembler::SResult r = pa.add_packet(packet(3, cLast, { 0x44 }));
  ok &= check("lost: mismatch reported", r.continuityMismatch && r.continuityIndex == 3 && r.expectedIndex == 2);
  ok &= check("lost: incomplete data group dropped", !r.dataGroupComplete);

  // the following packets must be accepted directly without further mismatches
  r = pa.add_packet(packet(0, cFirst, { 0x55 }));
  ok &= check("lost: resynchronized to received index", !r.continuityMismatch);
  r = pa.add_packet(packet(1, cLast, { 0x66 }));
  ok &= check("lost: next data group complete", !r.continuityMismatch && r.dataGroupComplete);
  ok &= check("lost: next data group content", pa.get_data_group() == bits_of({ 0x55, 0x66 }));
  return ok;
}

bool test_mismatch_on_first_packet_is_used()
{
  bool ok = true;
  PacketAssembler pa;
  pa.add_packet(packet(0, cSingle, { 0x11 }));
  // packets 1 and 2 are lost, the packet after the gap starts a new data group and must not be dropped
  PacketAssembler::SResult r = pa.add_packet(packet(3, cSingle, { 0x22 }));
  ok &= check("gap: mismatch reported", r.continuityMismatch);
  ok &= check("gap: packet after gap is used", r.dataGroupComplete && pa.get_data_group() == bits_of({ 0x22 }));
  return ok;
}

bool test_no_mismatch_on_start()
{
  PacketAssembler pa;
  const PacketAssembler::SResult r = pa.add_packet(packet(2, cSingle, { 0x11 }));
  return check("start: no mismatch at first packet", !r.continuityMismatch && r.dataGroupComplete);
}

bool test_orphan_packets()
{
  bool ok = true;
  PacketAssembler pa;
  PacketAssembler::SResult r = pa.add_packet(packet(0, cIntermediate, { 0x11 }));
  ok &= check("orphan: intermediate without first ignored", !r.dataGroupComplete);
  r = pa.add_packet(packet(1, cLast, { 0x22 }));
  ok &= check("orphan: last without first ignored", !r.dataGroupComplete);
  return ok;
}

bool test_invalid_length()
{
  bool ok = true;
  PacketAssembler pa;
  std::vector<u8> p = packet(0, cSingle, {});
  for (i32 i = 0; i < 7; ++i)
  {
    p[17 + i] = 1; // useful length 127 bytes exceeds the packet
  }
  ok &= check("length: too long useful length rejected", !pa.add_packet(p).dataGroupComplete);
  ok &= check("length: too short packet rejected", !pa.add_packet(std::vector<u8>(20, 0)).dataGroupComplete);
  return ok;
}
}

int main()
{
  bool ok = true;
  ok &= test_assemble_series();
  ok &= test_resync_after_lost_packet();
  ok &= test_mismatch_on_first_packet_is_used();
  ok &= test_no_mismatch_on_start();
  ok &= test_orphan_packets();
  ok &= test_invalid_length();

  if (!ok)
  {
    std::fprintf(stderr, "packet_assembler_test FAILED\n");
    return 1;
  }
  std::printf("packet_assembler_test passed\n");
  return 0;
}
