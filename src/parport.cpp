// parport.cpp:
//
// This file is part of the VSCP (https://www.vscp.org)
//
// The MIT License (MIT)
//
// Copyright © 2000-2026 Ake Hedman and contributors, the VSCP Project
// <info@vscp.org>
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.
//
// ----------------------------------------------------------------------------
//  Access to the data pins of a PC parallel port.
//
//  Linux: the ppdev interface. ppdev needs no root rights and no raw I/O port
//  access: the user needs read/write access to /dev/parportN (normally the lp
//  group).
//
//  Windows: user programs cannot reach I/O ports, so the free InpOut32 /
//  InpOutx64 driver (https://www.highrez.co.uk/downloads/inpout32/) is used.
//  Its DLL is loaded when the port is opened, so it is not needed to build
//  the driver, nor to use the simulated port.
// ----------------------------------------------------------------------------

#ifdef WIN32
#include "StdAfx.h"
#endif

#include <errno.h>
#include <stdlib.h>
#include <string.h>

#ifdef WIN32
#include <algorithm>
#include <cctype>
#else
#include <fcntl.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include <linux/parport.h>
#include <linux/ppdev.h>
#endif

#include "parport.h"

///////////////////////////////////////////////////////////////////////////////
// Constructor
//

CParPort::CParPort(void)
{
#ifdef WIN32
  m_hInpOut = NULL;
  m_out32   = NULL;
  m_inp32   = NULL;
  m_address = 0;
#endif
  m_fd        = -1;
  m_bOpen     = false;
  m_bSimulate = false;
  m_value     = 0;
}

///////////////////////////////////////////////////////////////////////////////
// Destructor
//

CParPort::~CParPort(void)
{
  close();
}

///////////////////////////////////////////////////////////////////////////////
// open
//

bool
CParPort::open(const std::string &device, bool bExclusive, const std::string &inpoutDll, std::string &errmsg)
{
  close();

  if (PARPORT_SIMULATE == device) {
    m_bSimulate = true;
    m_bOpen     = true;
    m_value     = 0;
    return true;
  }

  m_bSimulate = false;

#ifdef WIN32
  (void) bExclusive;

  // The I/O address: LPT1-LPT3 or a number (0x378, 888, ...)
  std::string dev = device;
  std::transform(dev.begin(), dev.end(), dev.begin(), [](unsigned char c) { return (char) std::toupper(c); });
  unsigned long address = 0;
  if ("LPT1" == dev) {
    address = 0x378;
  }
  else if ("LPT2" == dev) {
    address = 0x278;
  }
  else if ("LPT3" == dev) {
    address = 0x3BC;
  }
  else {
    char *pend = NULL;
    address    = strtoul(device.c_str(), &pend, 0);
    if ((NULL == pend) || (0 != *pend) || (0 == address) || (address > 0xFFFF)) {
      errmsg = "'" + device + "' is not a port: use the I/O address of the port (for example 0x378), LPT1, LPT2, LPT3 or simulate";
      return false;
    }
  }

  std::string dll = inpoutDll;
  if (dll.empty()) {
    dll = (8 == sizeof(void *)) ? "inpoutx64.dll" : "inpout32.dll";
  }
  m_hInpOut = LoadLibraryA(dll.c_str());
  if (NULL == m_hInpOut) {
    errmsg = "Failed to load " + dll + " (install InpOut32/InpOutx64 from https://www.highrez.co.uk/downloads/inpout32/ and put the DLL next to the driver, or set inpout-dll)";
    return false;
  }
  m_out32                                    = (lpOut32) GetProcAddress(m_hInpOut, "Out32");
  m_inp32                                    = (lpInp32) GetProcAddress(m_hInpOut, "Inp32");
  lpIsInpOutDriverOpen pIsInpOutDriverOpen = (lpIsInpOutDriverOpen) GetProcAddress(m_hInpOut, "IsInpOutDriverOpen");
  if ((NULL == m_out32) || (NULL == m_inp32)) {
    errmsg = dll + " is not an InpOut DLL (Out32/Inp32 are missing)";
    close();
    return false;
  }
  if ((NULL != pIsInpOutDriverOpen) && !pIsInpOutDriverOpen()) {
    errmsg = "The InpOut kernel driver could not be started (run the program as administrator once so InpOut can install it)";
    close();
    return false;
  }
  m_address = static_cast<uint16_t>(address);

  // Data pins as outputs: bit 5 of the control register (base + 2) is the
  // direction of a bidirectional port, 0 is output
  short control = m_inp32(static_cast<short>(m_address + 2));
  m_out32(static_cast<short>(m_address + 2), static_cast<short>(control & ~0x20));

  m_bOpen = true;

  // Start from what the pins are now
  uint8_t value = 0;
  if (read(value)) {
    m_value = value;
  }

  return true;
#else
  (void) inpoutDll;
  m_fd = ::open(device.c_str(), O_RDWR);
  if (m_fd < 0) {
    errmsg = "Failed to open " + device + ": " + strerror(errno);
    if (EACCES == errno) {
      errmsg += " (add the user to the group that owns the device, normally lp)";
    }
    else if (ENOENT == errno) {
      errmsg += " (is the ppdev kernel module loaded? modprobe ppdev)";
    }
    return false;
  }

  // Exclusive access must be asked for before the port is claimed
  if (bExclusive && (ioctl(m_fd, PPEXCL) < 0)) {
    errmsg = "Failed to get exclusive access to " + device + ": " + strerror(errno);
    ::close(m_fd);
    m_fd = -1;
    return false;
  }

  if (ioctl(m_fd, PPCLAIM) < 0) {
    errmsg = "Failed to claim " + device + ": " + strerror(errno) + " (is it used by another program?)";
    ::close(m_fd);
    m_fd = -1;
    return false;
  }

  // Compatibility (SPP) mode with the data pins as outputs
  int mode = IEEE1284_MODE_COMPAT;
  if (ioctl(m_fd, PPSETMODE, &mode) < 0) {
    errmsg = "Failed to set compatibility mode on " + device + ": " + strerror(errno);
    ioctl(m_fd, PPRELEASE);
    ::close(m_fd);
    m_fd = -1;
    return false;
  }

  // Data direction: 0 is forward (output). Ports without bidirectional
  // support refuse this call but are always outputs, so it is not an error.
  int dir = 0;
  ioctl(m_fd, PPDATADIR, &dir);

  m_bOpen = true;

  // Start from what the pins are now
  uint8_t value = 0;
  if (read(value)) {
    m_value = value;
  }

  return true;
#endif
}

///////////////////////////////////////////////////////////////////////////////
// close
//

void
CParPort::close(void)
{
#ifdef WIN32
  if (NULL != m_hInpOut) {
    FreeLibrary(m_hInpOut);
    m_hInpOut = NULL;
  }
  m_out32 = NULL;
  m_inp32 = NULL;
#endif
#ifndef WIN32
  if (m_fd >= 0) {
    ioctl(m_fd, PPRELEASE);
    ::close(m_fd);
  }
#endif
  m_fd    = -1;
  m_bOpen = false;
}

///////////////////////////////////////////////////////////////////////////////
// write
//

bool
CParPort::write(uint8_t value)
{
  if (!m_bOpen) {
    return false;
  }

  if (!m_bSimulate) {
#ifdef WIN32
    m_out32(static_cast<short>(m_address), static_cast<short>(value));
#else
    unsigned char data = value;
    if (ioctl(m_fd, PPWDATA, &data) < 0) {
      return false;
    }
#endif
  }

  m_value = value;
  return true;
}

///////////////////////////////////////////////////////////////////////////////
// read
//

bool
CParPort::read(uint8_t &value)
{
  if (!m_bOpen) {
    return false;
  }

  if (m_bSimulate) {
    value = m_value;
    return true;
  }

#ifdef WIN32
  value = static_cast<uint8_t>(m_inp32(static_cast<short>(m_address)) & 0xFF);
#else
  unsigned char data = 0;
  if (ioctl(m_fd, PPRDATA, &data) < 0) {
    return false;
  }
  value = data;
#endif
  return true;
}
