#include "fpad.h"

#include <cstdio>

namespace
{
bool check(const char* const iName, const bool iCondition)
{
  if (iCondition)
  {
    return true;
  }
  std::fprintf(stderr, "%s failed\n", iName);
  return false;
}
}

int main()
{
  bool ok = true;

  // L1: b7..b6 F-PAD type, b5..b4 X-PAD indicator, b3..b0 Byte L indicator
  ok &= check("Byte L indicator 0000 (in-house) is no DRC", !FPad::is_drc_signalled(0x00));
  ok &= check("Byte L indicator 0001 is DRC", FPad::is_drc_signalled(0x01));
  ok &= check("DRC with short X-PAD", FPad::is_drc_signalled(0x11));
  ok &= check("DRC with variable X-PAD", FPad::is_drc_signalled(0x21));
  ok &= check("other Byte L indicator is no DRC", !FPad::is_drc_signalled(0x02));
  ok &= check("Byte L indicator 1001 is no DRC", !FPad::is_drc_signalled(0x09));
  ok &= check("F-PAD type 01 is no DRC", !FPad::is_drc_signalled(0x41));
  ok &= check("F-PAD type 11 is no DRC", !FPad::is_drc_signalled(0xC1));

  // L0: b7..b2 DRC value, b1 CI flag, b0 Z bit
  ok &= check("DRC value 0", FPad::get_drc_value(0x00) == 0);
  ok &= check("DRC value max", FPad::get_drc_value(0xFC) == 63);
  ok &= check("CI flag and Z bit are ignored", FPad::get_drc_value(0x07) == 1);
  ok &= check("DRC value 42", FPad::get_drc_value((u8)(42 << 2)) == 42);

  // ScF-CRC size: depends on the bit rate per channel with 48 kHz, always 4 bytes with 24 kHz
  ok &= check("ScF-CRC 48 kHz mono 48 kbit/s", FPad::get_scf_crc_size(48, true, 48000) == 2);
  ok &= check("ScF-CRC 48 kHz mono 56 kbit/s", FPad::get_scf_crc_size(56, true, 48000) == 4);
  ok &= check("ScF-CRC 48 kHz stereo 96 kbit/s", FPad::get_scf_crc_size(96, false, 48000) == 2);
  ok &= check("ScF-CRC 48 kHz stereo 112 kbit/s", FPad::get_scf_crc_size(112, false, 48000) == 4);
  ok &= check("ScF-CRC 48 kHz stereo 160 kbit/s", FPad::get_scf_crc_size(160, false, 48000) == 4);
  ok &= check("ScF-CRC 24 kHz mono 32 kbit/s", FPad::get_scf_crc_size(32, true, 24000) == 4);
  ok &= check("ScF-CRC 24 kHz stereo 64 kbit/s", FPad::get_scf_crc_size(64, false, 24000) == 4);

  return ok ? 0 : 1;
}
