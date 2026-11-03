// diag.h - the boot banner, kept in memory and served over HTTP.
//
// WHY
// ---
// On 27 Sep 2026 DW-01 ran two complete dryer cycles and logged nothing, and
// there was no way to find out why. A bonded unit in POWER_MODE 1 has:
//
//   - no serial   the C6's USB-Serial/JTAG is on-die, so deep sleep takes the
//                 port with it, and the banner is gone before you can attach
//   - no LAN      netServer.tick() lives in loop(), which never runs
//   - no button   the BOOT button is inside the sealed case
//
// Every diagnosis this project has made today came from the boot banner: the
// wire=1 line, the quiet-window override, the MQTT timeout, the thermal
// registers, the delivery channel. All of it written to a port that does not
// exist on the hardware the fleet is built from.
//
// So the banner now also goes into a ring buffer, and the buffer is served at
// /api/diag.txt from both the AP portal and the LAN server.
//
// RTC MEMORY, SPECIFICALLY
// ------------------------
// RTC_NOINIT_ATTR survives deep sleep and survives a software reset, and is NOT
// cleared at startup. That is the whole point: a battery unit's last several
// wakes are still readable when someone finally connects hours later. Ordinary
// RAM would hold only the wake you are looking at, which on a device that
// reboots every wake is almost nothing.
//
// It does not survive a power cycle or a USB flash, which is correct -- after
// either of those the log describes a machine that no longer exists.
//
// SIZE
// ----
// 3 KB. RTC slow memory is 8 KB total on the C6 and RtcState already lives
// there, so this is not free; it is sized to hold roughly the last four or five
// wakes' banners, which is what "what has it been doing" actually needs.

#pragma once

#include <Arduino.h>
#include <stdarg.h>

namespace laundry {

static const size_t DIAG_SIZE = 3072;

// Not zero-initialised on purpose -- see the header comment. diagBegin()
// validates the magic instead, so garbage from a cold power-up is discarded
// rather than served as if it were log content.
RTC_NOINIT_ATTR static char diagBuf[DIAG_SIZE];
RTC_NOINIT_ATTR static uint16_t diagHead;
RTC_NOINIT_ATTR static uint8_t diagWrapped;
RTC_NOINIT_ATTR static uint32_t diagMagic;

static const uint32_t DIAG_MAGIC = 0x44494147;  // "DIAG"

inline void diagBegin() {
  if (diagMagic == DIAG_MAGIC && diagHead < DIAG_SIZE) return;  // keep history
  diagMagic = DIAG_MAGIC;
  diagHead = 0;
  diagWrapped = 0;
  diagBuf[0] = 0;
}

// CAPTURE GATE. Plain RAM, reset every boot, deliberately not in RTC.
//
// setup() runs in full on every wake, so without this the ring holds 1261 bytes
// of identical banner per wake and 2.4 wakes of history -- about 36 minutes
// idle, and roughly two minutes during a motion-active spell, which is exactly
// when you want it.
//
// Serial always gets everything: a developer on USB is looking at one boot and
// wants the lot. The ring is a scarce, long-lived record and gets only what
// differs between wakes.
static bool diagCapture = true;
inline void diagSetCapture(bool on) { diagCapture = on; }

inline void diagPut(const char* s) {
  if (!diagCapture) return;
  if (diagMagic != DIAG_MAGIC) diagBegin();
  while (*s) {
    diagBuf[diagHead++] = *s++;
    if (diagHead >= DIAG_SIZE) {
      diagHead = 0;
      diagWrapped = 1;
    }
  }
}

// Everything below writes to Serial AND to the ring, so a developer on USB sees
// exactly what a technician on the portal sees. Two different renderings of the
// same events is how they drift.
inline void dlogf(const char* fmt, ...) {
  char line[256];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(line, sizeof(line), fmt, ap);
  va_end(ap);
  Serial.print(line);
  diagPut(line);
}

inline void dlogln(const char* s) {
  Serial.println(s);
  diagPut(s);
  diagPut("\n");
}

inline void dlogln(const String& s) { dlogln(s.c_str()); }

inline void dlogln() {
  Serial.println();
  diagPut("\n");
}

// Oldest-first copy of the ring. Caller supplies the buffer; returns length.
//
// Reassembled here rather than served as two chunks because the consumer is a
// person reading a text file, and a log that starts in the middle of a line and
// wraps to the beginning is worse than no log.
inline size_t diagRead(char* out, size_t cap) {
  if (diagMagic != DIAG_MAGIC || cap == 0) {
    if (cap) out[0] = 0;
    return 0;
  }
  size_t n = 0;
  if (diagWrapped) {
    for (size_t i = diagHead; i < DIAG_SIZE && n + 1 < cap; ++i) {
      out[n++] = diagBuf[i];
    }
  }
  for (size_t i = 0; i < diagHead && n + 1 < cap; ++i) out[n++] = diagBuf[i];
  out[n] = 0;
  return n;
}

}  // namespace laundry
