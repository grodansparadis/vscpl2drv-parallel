// test-parallel.cpp
//
// Loads the driver through the VSCP Level II driver API (VSCPOpen, VSCPWrite,
// VSCPRead, VSCPClose) with a simulated port and checks what TurnOn/TurnOff
// events do: the driver must answer with CLASS1.INFORMATION On/Off for the
// pin it set or cleared, and must ignore events that are not for it.
//
// Usage: test-parallel <path to the driver shared library>
//
// This file is part of the VSCP (https://www.vscp.org)
//
// The MIT License (MIT)
//
// Copyright © 2000-2026 Ake Hedman and contributors, the VSCP Project
// <info@vscp.org>
//

#if defined(_WIN32) || defined(_WIN64)
#ifndef WIN32
#define WIN32
#endif
#include <windows.h>
#else
#include <dlfcn.h>
#endif

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include <vscp.h>
#include <vscp-class.h>
#include <vscp-type.h>

// The driver API
typedef long (*fnOpen)(const char *, const char *);
typedef int (*fnClose)(long);
typedef int (*fnWrite)(long, const vscpEvent *, unsigned long);
typedef int (*fnRead)(long, vscpEvent *, unsigned long);
typedef unsigned long (*fnGetVersion)(void);

static fnOpen pOpen;
static fnClose pClose;
static fnWrite pWrite;
static fnRead pRead;
static fnGetVersion pGetVersion;

static int g_failed = 0;
static int g_passed = 0;

// The driver's GUID
static const uint8_t g_guid[16] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFC,
                                    0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x00, 0x01 };

static void
check(bool ok, const std::string &what)
{
  if (ok) {
    g_passed++;
    printf("PASS: %s\n", what.c_str());
  }
  else {
    g_failed++;
    printf("FAIL: %s\n", what.c_str());
  }
}

// The driver configuration: a simulated port, no logging
static std::string
config(const std::string &extra)
{
  return std::string("{ \"device\" : \"simulate\", ") + extra +
         " \"logging\" : { \"console-enable-log\" : false, \"file-enable-log\" : false } }";
}

// Send a CLASS1.CONTROL event (or CLASS2.LEVEL1.CONTROL with a GUID first)
static void
send(long h, uint16_t vscp_class, uint16_t vscp_type, const std::vector<uint8_t> &data)
{
  vscpEvent ev;
  memset(&ev, 0, sizeof(ev));
  ev.head       = VSCP_PRIORITY_NORMAL;
  ev.vscp_class = vscp_class;
  ev.vscp_type  = vscp_type;
  ev.sizeData   = static_cast<uint16_t>(data.size());
  ev.pdata      = ev.sizeData ? const_cast<uint8_t *>(data.data()) : NULL;
  if (0 != pWrite(h, &ev, 100)) {
    check(false, "VSCPWrite");
  }
}

// Read one event from the driver. Returns false on timeout.
static bool
receive(long h, uint16_t &vscp_class, uint16_t &vscp_type, std::vector<uint8_t> &data, uint8_t *guid = NULL)
{
  vscpEvent ev;
  memset(&ev, 0, sizeof(ev));
  if (0 != pRead(h, &ev, 500)) {
    return false;
  }
  vscp_class = ev.vscp_class;
  vscp_type  = ev.vscp_type;
  data.assign(ev.pdata, ev.pdata + ev.sizeData);
  if (NULL != guid) {
    memcpy(guid, ev.GUID, 16);
  }
  delete[] ev.pdata;
  return true;
}

// Expect CLASS1.INFORMATION On/Off for an index from the driver
static void
expectState(long h, bool bOn, uint8_t index, const std::string &what)
{
  uint16_t c = 0, t = 0;
  std::vector<uint8_t> data;
  uint8_t guid[16];
  bool ok = receive(h, c, t, data, guid) && (VSCP_CLASS1_INFORMATION == c) &&
            ((bOn ? VSCP_TYPE_INFORMATION_ON : VSCP_TYPE_INFORMATION_OFF) == t) && (data.size() == 3) &&
            (data[0] == index) && (0 == memcmp(guid, g_guid, 16));
  check(ok, what);
}

// Expect no event from the driver
static void
expectNothing(long h, const std::string &what)
{
  uint16_t c = 0, t = 0;
  std::vector<uint8_t> data;
  check(!receive(h, c, t, data), what);
}

int
main(int argc, char *argv[])
{
  // Unbuffered: if the test is stopped, what it printed is not lost
  setvbuf(stdout, NULL, _IONBF, 0);

  if (argc < 2) {
    fprintf(stderr, "Usage: %s <path to the driver>\n", argv[0]);
    return 2;
  }

#ifdef WIN32
  HMODULE lib = LoadLibraryA(argv[1]);
  if (NULL == lib) {
    fprintf(stderr, "Failed to load %s (error %lu)\n", argv[1], GetLastError());
    return 2;
  }
#define SYM(name) GetProcAddress(lib, name)
#else
  void *lib = dlopen(argv[1], RTLD_NOW);
  if (NULL == lib) {
    fprintf(stderr, "Failed to load %s: %s\n", argv[1], dlerror());
    return 2;
  }
#define SYM(name) dlsym(lib, name)
#endif

  pOpen       = (fnOpen) SYM("VSCPOpen");
  pClose      = (fnClose) SYM("VSCPClose");
  pWrite      = (fnWrite) SYM("VSCPWrite");
  pRead       = (fnRead) SYM("VSCPRead");
  pGetVersion = (fnGetVersion) SYM("VSCPGetVersion");
  if (!pOpen || !pClose || !pWrite || !pRead || !pGetVersion) {
    fprintf(stderr, "The driver does not have the Level II driver API\n");
    return 2;
  }
  printf("Driver version 0x%08lX\n", pGetVersion());

  // ---- Index 0-7 are D0-D7, zone 0, subzone 0 ----

  long h = pOpen(config("").c_str(), (const char *) g_guid);
  check(0 != h, "VSCPOpen with a simulated port");
  if (0 == h) {
    return 1;
  }

  send(h, VSCP_CLASS1_CONTROL, VSCP_TYPE_CONTROL_TURNON, { 3, 0, 0 });
  expectState(h, true, 3, "TurnOn index 3 sets D3 and reports On 3");

  send(h, VSCP_CLASS1_CONTROL, VSCP_TYPE_CONTROL_TURNOFF, { 3, 0, 0 });
  expectState(h, false, 3, "TurnOff index 3 clears D3 and reports Off 3");

  send(h, VSCP_CLASS1_CONTROL, VSCP_TYPE_CONTROL_TURNON, { 7, 255, 255 });
  expectState(h, true, 7, "TurnOn index 7 for all zones/subzones");

  send(h, VSCP_CLASS1_CONTROL, VSCP_TYPE_CONTROL_TURNON, { 0 });
  expectState(h, true, 0, "TurnOn with only an index (no zone/subzone)");

  send(h, VSCP_CLASS1_CONTROL, VSCP_TYPE_CONTROL_TURNON, { 8, 0, 0 });
  expectNothing(h, "Index 8 is not a pin: ignored");

  send(h, VSCP_CLASS1_CONTROL, VSCP_TYPE_CONTROL_TURNON, { 1, 5, 0 });
  expectNothing(h, "Other zone: ignored");

  send(h, VSCP_CLASS1_CONTROL, VSCP_TYPE_CONTROL_TURNON, { 1, 0, 9 });
  expectNothing(h, "Other subzone: ignored");

  send(h, VSCP_CLASS1_CONTROL, VSCP_TYPE_CONTROL_TURNON, {});
  expectNothing(h, "TurnOn without an index: ignored");

  send(h, VSCP_CLASS1_CONTROL, 7 /* Start */, { 1, 0, 0 });
  expectNothing(h, "Other CLASS1.CONTROL type: ignored");

  send(h, VSCP_CLASS1_INFORMATION, VSCP_TYPE_INFORMATION_ON, { 1, 0, 0 });
  expectNothing(h, "Other class: ignored");

  std::vector<uint8_t> l2(g_guid, g_guid + 16);
  l2.insert(l2.end(), { 2, 0, 0 });
  send(h, VSCP_CLASS2_LEVEL1_CONTROL, VSCP_TYPE_CONTROL_TURNON, l2);
  expectState(h, true, 2, "CLASS2.LEVEL1.CONTROL TurnOn with the driver's GUID");

  l2[15] ^= 0xFF;
  send(h, VSCP_CLASS2_LEVEL1_CONTROL, VSCP_TYPE_CONTROL_TURNOFF, l2);
  expectNothing(h, "CLASS2.LEVEL1.CONTROL with another GUID: ignored");

  check(0 == pClose(h), "VSCPClose");

  // ---- Index offset 8, zone 1, subzone 2, initial value 0x05, state on start ----

  h = pOpen(config("\"index-offset\" : 8, \"zone\" : 1, \"subzone\" : 2, \"initial-value\" : 5, "
                   "\"report-on-start\" : true,")
              .c_str(),
            (const char *) g_guid);
  check(0 != h, "VSCPOpen again in the same process (index offset 8)");
  if (0 == h) {
    return 1;
  }

  for (uint8_t bit = 0; bit < 8; bit++) {
    expectState(h, (0x05 >> bit) & 1, 8 + bit, "State on start, initial value 0x05: D" + std::to_string(bit));
  }

  send(h, VSCP_CLASS1_CONTROL, VSCP_TYPE_CONTROL_TURNON, { 15, 1, 2 });
  expectState(h, true, 15, "Index 15 is D7 with offset 8");

  send(h, VSCP_CLASS1_CONTROL, VSCP_TYPE_CONTROL_TURNON, { 0, 1, 2 });
  expectNothing(h, "Index 0 is not a pin with offset 8: ignored");

  send(h, VSCP_CLASS1_CONTROL, VSCP_TYPE_CONTROL_TURNON, { 9, 0, 2 });
  expectNothing(h, "Zone 0 when the driver is in zone 1: ignored");

  check(0 == pClose(h), "VSCPClose");

  // ---- report-state off ----

  h = pOpen(config("\"report-state\" : false,").c_str(), (const char *) g_guid);
  check(0 != h, "VSCPOpen with report-state off");
  if (0 != h) {
    send(h, VSCP_CLASS1_CONTROL, VSCP_TYPE_CONTROL_TURNON, { 1, 0, 0 });
    expectNothing(h, "No state report when report-state is off");
    check(0 == pClose(h), "VSCPClose");
  }

  // ---- A port that does not exist ----

#ifdef WIN32
  const char *badport = "{ \"device\" : \"not-a-port\", \"logging\" : { \"console-enable-log\" : false } }";
#else
  const char *badport = "{ \"device\" : \"/dev/parport-does-not-exist\", \"logging\" : { \"console-enable-log\" : false } }";
#endif
  h = pOpen(badport, (const char *) g_guid);
  check(0 == h, "VSCPOpen fails for a port that does not exist");
  if (0 != h) {
    pClose(h);
  }

  printf("\n%d passed, %d failed\n", g_passed, g_failed);
  printf("Leaving the test program\n");
  return g_failed ? 1 : 0;
}
