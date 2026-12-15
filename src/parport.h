// parport.h:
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
//  Access to the eight data pins (D0-D7) of a PC parallel port: through the
//  ppdev interface (/dev/parportN) on Linux, through the InpOut32/InpOutx64
//  driver (I/O address such as 0x378) on Windows, or to a simulated port in
//  memory on both.
// ----------------------------------------------------------------------------

#if !defined(VSCP_PARPORT_H__INCLUDED_)
#define VSCP_PARPORT_H__INCLUDED_

#include <stdint.h>
#include <string>

#ifdef WIN32
#include <windows.h>
#endif

// Device name that selects the simulated port
#define PARPORT_SIMULATE "simulate"

///////////////////////////////////////////////////////////////////////////////
// CParPort
//
// The data register of a parallel port. Pin D0 is bit 0, pin D7 is bit 7.
// The port is claimed when it is opened and released when it is closed.
//

class CParPort {

public:
  CParPort(void);
  ~CParPort(void);

  /*!
    @brief Open and claim the port
    @param device Linux: path to the ppdev device (for example
      /dev/parport0). Windows: the I/O address of the port (for example 0x378)
      or LPT1, LPT2 or LPT3. "simulate" gives a port in memory.
    @param bExclusive Linux: ask for exclusive access (no other driver, such
      as lp, can use the port while it is open). Not used on Windows.
    @param inpoutDll Windows: path or name of the InpOut DLL. Empty for
      inpoutx64.dll (64-bit) or inpout32.dll (32-bit). Not used on Linux.
    @param errmsg Set to a description of the problem if the open fails
    @return true on success
  */
  bool open(const std::string &device, bool bExclusive, const std::string &inpoutDll, std::string &errmsg);

  /*!
    @brief Release and close the port
  */
  void close(void);

  /*!
    @brief Check if the port is open
    @return true if open
  */
  bool isOpen(void) const { return m_bOpen; }

  /*!
    @brief Check if the port is simulated
    @return true if the port is the simulated one
  */
  bool isSimulated(void) const { return m_bSimulate; }

  /*!
    @brief Write all eight data pins
    @param value New value for D0-D7
    @return true on success
  */
  bool write(uint8_t value);

  /*!
    @brief Read the data pins
    @param value Set to the current value of D0-D7
    @return true on success
  */
  bool read(uint8_t &value);

  /*!
    @brief The last value written to the data pins
    @return Value of D0-D7
  */
  uint8_t getValue(void) const { return m_value; }

private:
#ifdef WIN32
  typedef void(__stdcall *lpOut32)(short, short);
  typedef short(__stdcall *lpInp32)(short);
  typedef BOOL(__stdcall *lpIsInpOutDriverOpen)(void);

  HMODULE m_hInpOut;   // The InpOut DLL
  lpOut32 m_out32;     // Write a byte to an I/O address
  lpInp32 m_inp32;     // Read a byte from an I/O address
  uint16_t m_address;  // I/O address of the data register
#endif
  int m_fd;            // File descriptor of the ppdev device (Linux)
  bool m_bOpen;        // True when open
  bool m_bSimulate;    // True for the simulated port
  uint8_t m_value;     // Last value written to D0-D7
};

#endif // !defined(VSCP_PARPORT_H__INCLUDED_)
