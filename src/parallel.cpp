// parallel.cpp:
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
//  The main driver class of the parallel port driver. TurnOn/TurnOff events
//  from the host set and clear the data pins of the port, and the driver
//  answers with CLASS1.INFORMATION On/Off events for the pins it changed.
// ----------------------------------------------------------------------------

#ifdef WIN32
#include "StdAfx.h"
#endif

#include <fstream>
#include <iostream>
#include <string>

#include <limits.h>
#include <stdlib.h>
#include <string.h>

#ifndef WIN32
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#endif

#include <vscp.h>
#include <vscphelper.h>

#include "spdlog/async.h"
#include "spdlog/sinks/rotating_file_sink.h"
#include "spdlog/sinks/stdout_color_sinks.h"

#include "parallel.h"

// Read an optional value from the configuration. A value of the wrong type or
// out of range is logged and the default is kept.
template<typename T>
static void
readConfigValue(const json &j, const char *name, T &value)
{
  if (!j.contains(name)) {
    return;
  }
  try {
    value = j[name].get<T>();
  }
  catch (const std::exception &ex) {
    spdlog::error("ReadConfig: Failed to read '{}' Error='{}'", name, ex.what());
  }
}

// Read a byte (0-255) from the configuration
static void
readConfigByte(const json &j, const char *name, uint8_t &value)
{
  int v = value;
  readConfigValue(j, name, v);
  if ((v < 0) || (v > 255)) {
    spdlog::error("ReadConfig: '{}' must be 0-255, is {}. {} is used.", name, v, value);
    return;
  }
  value = static_cast<uint8_t>(v);
}

// Read a port value (0-255) or -1 (leave the pins as they are)
static void
readConfigPortValue(const json &j, const char *name, int &value)
{
  int v = value;
  readConfigValue(j, name, v);
  if ((v < -1) || (v > 255)) {
    spdlog::error("ReadConfig: '{}' must be -1 or 0-255, is {}. {} is used.", name, v, value);
    return;
  }
  value = v;
}

// The driver's logger is the default spdlog logger of the library. When an
// instance is closed it is replaced by one without sinks, so a later
// instance in the same process (a driver restart, a failed open followed by
// a new one) can log and set up its own. spdlog::shutdown() is not used: it
// would destroy the thread pool another instance may still use.
static void
releaseLogger(void)
{
  spdlog::drop("logger");
  spdlog::drop("vscpl2drv-parallel-idle");
  spdlog::set_default_logger(std::make_shared<spdlog::logger>("vscpl2drv-parallel-idle"));
}

// Forward declaration of worker thread
#ifdef WIN32
DWORD WINAPI
workerThread(LPVOID pData);
#else
void *
workerThread(void *pData);
#endif

////////////////////////////////////////////////////////////////////////////////
// Constructor
//

CParallelDrv::CParallelDrv(void)
{
  m_bQuit = false;

#ifdef WIN32
  // Initialize Windows sockets
  WSADATA wsaData;
  int iResult = WSAStartup(MAKEWORD(2, 2), &wsaData);
  if (iResult != 0) {
    spdlog::error("WSAStartup failed: {0}", iResult);
  }
#endif

  vscp_clearVSCPFilter(&m_rxfilter); // Accept all events

#ifdef WIN32
  m_workerThread = NULL;
#else
  m_workerThread = 0;
#endif
  m_bDebug       = false;
  m_bWriteEnable = false;
  m_maxQueueSize = MAX_ITEMS_IN_QUEUE;

// Initialise semaphores
#ifdef WIN32
  m_semSendQueue    = CreateSemaphore(NULL, 0, MAX_ITEMS_IN_QUEUE, NULL);
  m_semReceiveQueue = CreateSemaphore(NULL, 0, MAX_ITEMS_IN_QUEUE, NULL);
#else
  sem_init(&m_semSendQueue, 0, 0);
  sem_init(&m_semReceiveQueue, 0, 0);
#endif

  // Initialise mutexes
  pthread_mutex_init(&m_mutexSendQueue, NULL);
  pthread_mutex_init(&m_mutexReceiveQueue, NULL);

  // Setting up logging defaults
  m_bConsoleLogEnable = true;
  m_consoleLogLevel   = spdlog::level::info;
  m_consoleLogPattern = "[vscpl2drv-parallel: %c] [%^%l%$] %v";

  m_bEnableFileLog = false;
  m_fileLogLevel   = spdlog::level::info;
  m_fileLogPattern = "[vscpl2drv-parallel: %c] [%^%l%$] %v";
#ifdef WIN32
  m_path_to_log_file = "vscpl2drv-parallel.log";
#else
  m_path_to_log_file = "/tmp/vscpl2drv-parallel.log";
#endif
  m_max_log_size  = 5242880; // 5 MB
  m_max_log_files = 7;

  // Init logging pool
  if (nullptr == spdlog::thread_pool()) {
    spdlog::init_thread_pool(8192, 1);
  }

  // Flush log every five seconds
  spdlog::flush_every(std::chrono::seconds(5));

  ////////////////////////////////////////////////////////
  //      Log files are configured in doLoadConfig      //
  ////////////////////////////////////////////////////////

  // Parallel port defaults
#ifdef WIN32
  m_device = "0x378";
#else
  m_device = "/dev/parport0";
#endif
  m_inpoutDll      = "";
  m_bExclusive     = false;
  m_zone           = 0;
  m_subzone        = 0;
  m_indexOffset    = 0;
  m_initialValue   = 0;
  m_closeValue     = -1;
  m_bReportState   = true;
  m_bReportOnStart = false;
}

////////////////////////////////////////////////////////////////////////////////
// Destructor
//

CParallelDrv::~CParallelDrv(void)
{
  close();

#ifdef WIN32
  CloseHandle(m_semSendQueue);
  CloseHandle(m_semReceiveQueue);
#else
  sem_destroy(&m_semSendQueue);
  sem_destroy(&m_semReceiveQueue);
#endif

  pthread_mutex_destroy(&m_mutexSendQueue);
  pthread_mutex_destroy(&m_mutexReceiveQueue);

  // Clear send queue
  while (!m_sendQueue.empty()) {
    vscpEvent *pEvent = m_sendQueue.front();
    m_sendQueue.pop_front();
    vscp_deleteEvent_v2(&pEvent);
  }

  // Clear receive queue
  while (!m_receiveQueue.empty()) {
    vscpEvent *pEvent = m_receiveQueue.front();
    m_receiveQueue.pop_front();
    vscp_deleteEvent_v2(&pEvent);
  }

#ifdef WIN32
  // Cleanup Windows sockets
  WSACleanup();
#endif
}

////////////////////////////////////////////////////////////////////////////////
// open
//

int
CParallelDrv::open(std::string &path, const uint8_t *pguid)
{
  int rv;

  // Must have a valid GUID
  if (NULL == pguid) {
    return VSCP_ERROR_PARAMETER;
  }

  // Set GUID
  m_guid.getFromArray(pguid);

  // Save path for config file
  m_path = path;

  // Read configuration file
  if (VSCP_ERROR_SUCCESS != (rv = doLoadConfig(path))) {
    spdlog::error("[vscpl2drv-parallel] Failed to load configuration file.");
    return rv;
  }

  // Open the port
  std::string errmsg;
  if (!m_port.open(m_device, m_bExclusive, m_inpoutDll, errmsg)) {
    spdlog::critical("[vscpl2drv-parallel] {}", errmsg);
    releaseLogger();
    return VSCP_ERROR_INIT_FAIL;
  }
  spdlog::info("[vscpl2drv-parallel] Opened {}{}.",
               m_device,
               m_port.isSimulated() ? " (simulated port, no hardware is used)" : "");

  if (m_initialValue >= 0) {
    if (!m_port.write(static_cast<uint8_t>(m_initialValue))) {
      spdlog::error("[vscpl2drv-parallel] Failed to write the initial value 0x{:02X}.", m_initialValue);
    }
  }
  spdlog::info("[vscpl2drv-parallel] Data pins D0-D7 are 0x{:02X}.", m_port.getValue());

  // Start the worker thread
  if (VSCP_ERROR_SUCCESS != start()) {
    spdlog::critical("[vscpl2drv-parallel] Failed to start driver.");
    m_port.close();
    releaseLogger();
    return VSCP_ERROR_INIT_FAIL;
  }

  // Everything is OK
  m_bQuit = false;

  return VSCP_ERROR_SUCCESS;
}

////////////////////////////////////////////////////////////////////////////////
// close
//

int
CParallelDrv::close(void)
{
  // Do nothing if already terminated
  if (m_bQuit) {
    releaseLogger();
    return VSCP_ERROR_SUCCESS;
  }

  // Stop the worker thread
  stop();

  // Leave the pins as configured and release the port
  if (m_port.isOpen()) {
    if (m_closeValue >= 0) {
      m_port.write(static_cast<uint8_t>(m_closeValue));
    }
    m_port.close();
  }

  releaseLogger();

  return VSCP_ERROR_SUCCESS;
}

///////////////////////////////////////////////////////////////////////////////
// doLoadConfig
//

int
CParallelDrv::doLoadConfig(std::string &path)
{
  // Take away possible whitespace
  vscp_trim(path);

  // If first character of path is "{" we expect path to be a JSON
  // configuration string for us to parse
  if ('{' == path.at(0)) {
    spdlog::info("Configuration appears to be a JSON string.");
    try {
      m_j_config = json::parse(path);
    }
    catch (json::parse_error) {
      spdlog::critical("Failed to parse JSON configuration.");
      return VSCP_ERROR_PARSING;
    }
    catch (std::exception &e) {
      spdlog::critical("Failed to parse configuration. Exception='{}'", e.what());
      return VSCP_ERROR_PARSING;
    }
    catch (...) {
      spdlog::critical("Failed to parse configuration due to unknown error.");
      return VSCP_ERROR_PARSING;
    }
  }
  // If path is a file read it
  else if (vscp_fileExists(path)) {
    spdlog::info("Configuration appears to be a file.");
    try {
      std::ifstream in(path, std::ifstream::in);
      in >> m_j_config;
    }
    catch (json::parse_error) {
      spdlog::critical("Failed to parse JSON configuration.");
      return VSCP_ERROR_PARSING;
    }
    catch (std::exception &e) {
      spdlog::critical("Failed to parse configuration. Exception='{}'", e.what());
      return VSCP_ERROR_PARSING;
    }
    catch (...) {
      spdlog::critical("Failed to parse configuration due to unknown error.");
      return VSCP_ERROR_PARSING;
    }
  }
  else {
    // Configuration file does not exist
    return VSCP_ERROR_PARAMETER;
  }

  // Enable extra debug output
  if (m_j_config.contains("debug")) {
    try {
      m_bDebug = m_j_config["debug"].get<bool>();
    }
    catch (const std::exception &ex) {
      spdlog::error("ReadConfig: Failed to read 'debug' Error='{0}'", ex.what());
    }
    catch (...) {
      spdlog::error("ReadConfig: Failed to read 'debug' due to unknown error.");
    }
  }
  else {
    spdlog::warn("ReadConfig: Failed to read 'debug' Defaults will be used.");
  }

  // write
  if (m_j_config.contains("write")) {
    try {
      m_bWriteEnable = m_j_config["write"].get<bool>();
    }
    catch (const std::exception &ex) {
      spdlog::error("ReadConfig: Failed to read 'write' Error='{0}'", ex.what());
    }
    catch (...) {
      spdlog::error("ReadConfig: Failed to read 'write' due to unknown error.");
    }
  }
  else {
    spdlog::warn("ReadConfig: Failed to read 'write' Defaults will be used.");
  }

  // Receive filter
  if (m_j_config.contains("rx-filter")) {
    try {
      std::string filter = m_j_config["rx-filter"].get<std::string>();
      if (!vscp_readFilterFromString(&m_rxfilter, filter.c_str())) {
        spdlog::error("ReadConfig: Failed to parse 'rx-filter' filter='{}'", filter);
      }
    }
    catch (const std::exception &ex) {
      spdlog::error("ReadConfig: Failed to read 'rx-filter' Error='{}'", ex.what());
    }
    catch (...) {
      spdlog::error("ReadConfig: Failed to read 'rx-filter' due to unknown error.");
    }
  }
  else {
    spdlog::warn("ReadConfig: Failed to read 'rx-filter' Defaults will be used.");
  }

  // Max queue size
  if (m_j_config.contains("max-queue-size")) {
    try {
      m_maxQueueSize = m_j_config["max-queue-size"].get<uint16_t>();
    }
    catch (const std::exception &ex) {
      spdlog::error("ReadConfig: Failed to read 'max-queue-size' Error='{}'", ex.what());
    }
    catch (...) {
      spdlog::error("ReadConfig: Failed to read 'max-queue-size' due to unknown error.");
    }
  }

  // Parallel port
  readConfigValue(m_j_config, "device", m_device);
  readConfigValue(m_j_config, "inpout-dll", m_inpoutDll);
  readConfigValue(m_j_config, "exclusive", m_bExclusive);
  readConfigByte(m_j_config, "zone", m_zone);
  readConfigByte(m_j_config, "subzone", m_subzone);
  readConfigByte(m_j_config, "index-offset", m_indexOffset);
  readConfigPortValue(m_j_config, "initial-value", m_initialValue);
  readConfigPortValue(m_j_config, "close-value", m_closeValue);
  readConfigValue(m_j_config, "report-state", m_bReportState);
  readConfigValue(m_j_config, "report-on-start", m_bReportOnStart);
  if (m_indexOffset > 248) {
    spdlog::error("ReadConfig: 'index-offset' must be 0-248 (D7 has index-offset + 7). 0 is used.");
    m_indexOffset = 0;
  }

  ///////////////////////////////////////////////////////////////////////////
  //                             Logging
  ///////////////////////////////////////////////////////////////////////////

  if (m_j_config.contains("logging") && m_j_config["logging"].is_object()) {

    json j = m_j_config["logging"];

    // Logging: file-enable-log
    if (j.contains("file-enable-log")) {
      try {
        m_bEnableFileLog = j["file-enable-log"].get<bool>();
      }
      catch (const std::exception &ex) {
        spdlog::error("ReadConfig: Failed to read 'file-enable-log' Error='{}'", ex.what());
      }
      catch (...) {
        spdlog::error("ReadConfig: Failed to read 'file-enable-log' due to unknown error.");
      }
    }

    // Logging: file-log-level
    if (j.contains("file-log-level")) {
      std::string str;
      try {
        str = j["file-log-level"].get<std::string>();
      }
      catch (const std::exception &ex) {
        spdlog::error("ReadConfig: Failed to read 'file-log-level' Error='{0}'", ex.what());
      }
      catch (...) {
        spdlog::error("ReadConfig: Failed to read 'file-log-level' due to unknown error.");
      }
      vscp_makeLower(str);
      if (std::string::npos != str.find("off")) {
        m_fileLogLevel = spdlog::level::off;
      }
      else if (std::string::npos != str.find("critical")) {
        m_fileLogLevel = spdlog::level::critical;
      }
      else if (std::string::npos != str.find("err")) {
        m_fileLogLevel = spdlog::level::err;
      }
      else if (std::string::npos != str.find("warn")) {
        m_fileLogLevel = spdlog::level::warn;
      }
      else if (std::string::npos != str.find("info")) {
        m_fileLogLevel = spdlog::level::info;
      }
      else if (std::string::npos != str.find("debug")) {
        m_fileLogLevel = spdlog::level::debug;
      }
      else if (std::string::npos != str.find("trace")) {
        m_fileLogLevel = spdlog::level::trace;
      }
      else {
        spdlog::error("ReadConfig: LOGGING 'file-log-level' has invalid value [{}]. Default value used.", str);
      }
    }

    // Logging: file-pattern
    if (j.contains("file-pattern")) {
      try {
        m_fileLogPattern = j["file-pattern"].get<std::string>();
      }
      catch (const std::exception &ex) {
        spdlog::error("ReadConfig: Failed to read 'file-pattern' Error='{}'", ex.what());
      }
      catch (...) {
        spdlog::error("ReadConfig: Failed to read 'file-pattern' due to unknown error.");
      }
    }

    // Logging: file-path
    if (j.contains("file-path")) {
      try {
        m_path_to_log_file = j["file-path"].get<std::string>();
      }
      catch (const std::exception &ex) {
        spdlog::error("ReadConfig: Failed to read 'file-path' Error='{}'", ex.what());
      }
      catch (...) {
        spdlog::error("ReadConfig: Failed to read 'file-path' due to unknown error.");
      }
    }

    // Logging: file-max-size
    if (j.contains("file-max-size")) {
      try {
        m_max_log_size = j["file-max-size"].get<uint32_t>();
      }
      catch (const std::exception &ex) {
        spdlog::error("ReadConfig: Failed to read 'file-max-size' Error='{}'", ex.what());
      }
      catch (...) {
        spdlog::error("ReadConfig: Failed to read 'file-max-size' due to unknown error.");
      }
    }

    // Logging: file-max-files
    if (j.contains("file-max-files")) {
      try {
        m_max_log_files = j["file-max-files"].get<uint16_t>();
      }
      catch (const std::exception &ex) {
        spdlog::error("ReadConfig: Failed to read 'file-max-files' Error='{}'", ex.what());
      }
      catch (...) {
        spdlog::error("ReadConfig: Failed to read 'file-max-files' due to unknown error.");
      }
    }

    // Logging: console-enable-log
    if (j.contains("console-enable-log")) {
      try {
        m_bConsoleLogEnable = j["console-enable-log"].get<bool>();
      }
      catch (const std::exception &ex) {
        spdlog::error("ReadConfig: Failed to read 'console-enable-log' Error='{}'", ex.what());
      }
      catch (...) {
        spdlog::error("ReadConfig: Failed to read 'console-enable-log' due to unknown error.");
      }
    }

    // Logging: console-log-level
    if (j.contains("console-log-level")) {
      std::string str;
      try {
        str = j["console-log-level"].get<std::string>();
      }
      catch (const std::exception &ex) {
        spdlog::error("ReadConfig: Failed to read 'console-log-level' Error='{0}'", ex.what());
      }
      catch (...) {
        spdlog::error("ReadConfig: Failed to read 'console-log-level' due to unknown error.");
      }
      vscp_makeLower(str);
      if (std::string::npos != str.find("off")) {
        m_consoleLogLevel = spdlog::level::off;
      }
      else if (std::string::npos != str.find("critical")) {
        m_consoleLogLevel = spdlog::level::critical;
      }
      else if (std::string::npos != str.find("err")) {
        m_consoleLogLevel = spdlog::level::err;
      }
      else if (std::string::npos != str.find("warn")) {
        m_consoleLogLevel = spdlog::level::warn;
      }
      else if (std::string::npos != str.find("info")) {
        m_consoleLogLevel = spdlog::level::info;
      }
      else if (std::string::npos != str.find("debug")) {
        m_consoleLogLevel = spdlog::level::debug;
      }
      else if (std::string::npos != str.find("trace")) {
        m_consoleLogLevel = spdlog::level::trace;
      }
      else {
        spdlog::error("ReadConfig: LOGGING 'console-log-level' has invalid value [{}]. Default value used.", str);
      }
    }

    // Logging: console-pattern
    if (j.contains("console-pattern")) {
      try {
        m_consoleLogPattern = j["console-pattern"].get<std::string>();
      }
      catch (const std::exception &ex) {
        spdlog::error("ReadConfig: Failed to read 'console-pattern' Error='{}'", ex.what());
      }
      catch (...) {
        spdlog::error("ReadConfig: Failed to read 'console-pattern' due to unknown error.");
      }
    }

  } // Logging
  else {
    spdlog::info("ReadConfig: No logging has been setup.");
  }

  ///////////////////////////////////////////////////////////////////////////
  //                          Setup logger
  ///////////////////////////////////////////////////////////////////////////

  // Console log
  auto console_sink = std::make_shared<spdlog::sinks::stdout_color_sink_mt>();

  if (m_bConsoleLogEnable) {
    console_sink->set_level(m_consoleLogLevel);
    console_sink->set_pattern(m_consoleLogPattern);
  }
  else {
    // If disabled set to off
    console_sink->set_level(spdlog::level::off);
  }

  std::vector<spdlog::sink_ptr> sinks{ console_sink };

  // The file log, if it is enabled. A log file that cannot be opened must not
  // stop the driver (spdlog throws): it then logs to the console only.
  std::string fileLogError;
  if (m_bEnableFileLog) {
    try {
      auto rotating_file_sink = std::make_shared<spdlog::sinks::rotating_file_sink_mt>(m_path_to_log_file.c_str(), m_max_log_size, m_max_log_files);
      rotating_file_sink->set_level(m_fileLogLevel);
      rotating_file_sink->set_pattern(m_fileLogPattern);
      sinks.push_back(rotating_file_sink);
    }
    catch (const std::exception &ex) {
      fileLogError = ex.what();
    }
  }
  auto logger = std::make_shared<spdlog::async_logger>("logger",
                                                       sinks.begin(),
                                                       sinks.end(),
                                                       spdlog::thread_pool(),
                                                       spdlog::async_overflow_policy::block);
  // The sinks have the levels: the logger passes everything to them
  logger->set_level(spdlog::level::trace);
  spdlog::drop("logger"); // From an earlier configuration of this or another instance
  spdlog::register_logger(logger);
  spdlog::set_default_logger(logger);

  if (!fileLogError.empty()) {
    // Shown on the console even when the console log is off
    fprintf(stderr, "[vscpl2drv-parallel] No log file: %s\n", fileLogError.c_str());
    spdlog::error("No log file: {}", fileLogError);
  }

  spdlog::debug("Read configuration.");

  return VSCP_ERROR_SUCCESS;
}

///////////////////////////////////////////////////////////////////////////////
// doSaveConfig
//

int
CParallelDrv::doSaveConfig(void)
{
  // The driver has no settings that can be changed remotely
  return VSCP_ERROR_SUCCESS;
}

////////////////////////////////////////////////////////////////////////////////
// start
//

int
CParallelDrv::start(void)
{
  spdlog::debug("[vscpl2drv-parallel] Starting worker thread...");

  m_bQuit = false;

#ifdef WIN32
  m_workerThread = CreateThread(NULL, 0, (LPTHREAD_START_ROUTINE) workerThread, this, 0, NULL);
  if (m_workerThread == NULL) {
    spdlog::error("[vscpl2drv-parallel] Unable to start the worker thread.");
    return VSCP_ERROR_ERROR;
  }
#else
  if (pthread_create(&m_workerThread, NULL, workerThread, this)) {
    spdlog::error("[vscpl2drv-parallel] Unable to start the worker thread.");
    return VSCP_ERROR_ERROR;
  }
#endif

  return VSCP_ERROR_SUCCESS;
}

////////////////////////////////////////////////////////////////////////////////
// stop
//

int
CParallelDrv::stop(void)
{
  // Tell the thread it's time to quit
  m_bQuit = true;

  spdlog::debug("[vscpl2drv-parallel] Terminating worker thread.");

// Wait for thread to finish and clean up
#ifdef WIN32
  if (m_workerThread == NULL) { // Check if thread was created
    // Not started
    return VSCP_ERROR_SUCCESS;
  }
  WaitForSingleObject(m_workerThread, INFINITE);
  CloseHandle(m_workerThread);
  m_workerThread = NULL; // Reset thread handle
#else
  if (!m_workerThread) { // Check if thread was created
    // Not started
    return VSCP_ERROR_SUCCESS;
  }
  pthread_join(m_workerThread, NULL);
  m_workerThread = 0; // Reset thread ID
#endif

  spdlog::debug("[vscpl2drv-parallel] Terminated worker thread.");

  return VSCP_ERROR_SUCCESS;
}

///////////////////////////////////////////////////////////////////////////////
// restart
//

int
CParallelDrv::restart(void)
{
  if (VSCP_ERROR_SUCCESS != stop()) {
    spdlog::warn("[vscpl2drv-parallel] Failed to stop driver.");
  }

  if (VSCP_ERROR_SUCCESS != start()) {
    spdlog::warn("[vscpl2drv-parallel] Failed to start driver.");
  }

  return VSCP_ERROR_SUCCESS;
}

////////////////////////////////////////////////////////////////////
// addEvent2SendQueue
//
//  Add event to send queue (host --> driver --> device)
//

int
CParallelDrv::addEvent2SendQueue(const vscpEvent *pEvent)
{
  pthread_mutex_lock(&m_mutexSendQueue);
  if (m_maxQueueSize && (m_sendQueue.size() >= m_maxQueueSize)) {
    pthread_mutex_unlock(&m_mutexSendQueue);
    spdlog::warn("[vscpl2drv-parallel] Send queue full, dropping event.");
    return VSCP_ERROR_FIFO_FULL;
  }
  m_sendQueue.push_back((vscpEvent *) pEvent);
#ifdef WIN32
  ReleaseSemaphore(m_semSendQueue, 1, NULL);
#else
  sem_post(&m_semSendQueue);
#endif
  pthread_mutex_unlock(&m_mutexSendQueue);
  return VSCP_ERROR_SUCCESS;
}

//////////////////////////////////////////////////////////////////////
// addEvent2ReceiveQueue
//
//  Add event to receive queue (device --> driver --> host)
//

int
CParallelDrv::addEvent2ReceiveQueue(const vscpEvent *pEvent)
{
  pthread_mutex_lock(&m_mutexReceiveQueue);
  if (m_maxQueueSize && (m_receiveQueue.size() >= m_maxQueueSize)) {
    pthread_mutex_unlock(&m_mutexReceiveQueue);
    spdlog::warn("[vscpl2drv-parallel] Receive queue full, dropping event.");
    return VSCP_ERROR_FIFO_FULL;
  }
  m_receiveQueue.push_back((vscpEvent *) pEvent);
  pthread_mutex_unlock(&m_mutexReceiveQueue);
#ifdef WIN32
  ReleaseSemaphore(m_semReceiveQueue, 1, NULL);
#else
  sem_post(&m_semReceiveQueue);
#endif
  return VSCP_ERROR_SUCCESS;
}

//////////////////////////////////////////////////////////////////////
// addEvent2ReceiveQueue
//

int
CParallelDrv::addEvent2ReceiveQueue(vscpEventEx &ex)
{
  vscpEvent *pev = new vscpEvent();
  if (NULL == pev) {
    spdlog::error("[vscpl2drv-parallel] addEvent2ReceiveQueue - Unable to allocate event storage.");
    return VSCP_ERROR_MEMORY;
  }

  pev->pdata = NULL;

  if (!vscp_convertEventExToEvent(pev, &ex)) {
    spdlog::error("[vscpl2drv-parallel] Failed to convert event from ex to ev.");
    vscp_deleteEvent(pev);
    return VSCP_ERROR_ERROR;
  }

  // The rx-filter is for events from the host (see handleEvent): the
  // driver's own state reports always go to the host
  if (VSCP_ERROR_SUCCESS != addEvent2ReceiveQueue(pev)) {
    vscp_deleteEvent(pev);
    return VSCP_ERROR_FIFO_FULL;
  }

  return VSCP_ERROR_SUCCESS;
}

///////////////////////////////////////////////////////////////////////////////
// handleEvent
//

bool
CParallelDrv::handleEvent(const vscpEvent *pEvent)
{
  if (NULL == pEvent) {
    return false;
  }

  // Events the filter does not let through are not for us
  if (!vscp_doLevel2Filter(pEvent, &m_rxfilter)) {
    return false;
  }

  // CLASS1.CONTROL, or CLASS2.LEVEL1.CONTROL with the driver's GUID in the
  // first 16 data bytes
  uint16_t offset = 0;
  if (VSCP_CLASS1_CONTROL == pEvent->vscp_class) {
    offset = 0;
  }
  else if (VSCP_CLASS2_LEVEL1_CONTROL == pEvent->vscp_class) {
    if ((pEvent->sizeData < 16) || (NULL == pEvent->pdata) || (0 != memcmp(pEvent->pdata, m_guid.getGUID(), 16))) {
      return false;
    }
    offset = 16;
  }
  else {
    return false;
  }

  bool bOn;
  if (VSCP_TYPE_CONTROL_TURNON == pEvent->vscp_type) {
    bOn = true;
  }
  else if (VSCP_TYPE_CONTROL_TURNOFF == pEvent->vscp_type) {
    bOn = false;
  }
  else {
    return false;
  }

  // Index, zone and subzone (data bytes 0-2). A missing zone/subzone is
  // taken as 255 (all).
  if ((NULL == pEvent->pdata) || (pEvent->sizeData < offset + 1)) {
    spdlog::debug("[vscpl2drv-parallel] TurnOn/TurnOff without an index is ignored.");
    return false;
  }
  uint8_t index   = pEvent->pdata[offset];
  uint8_t zone    = (pEvent->sizeData > offset + 1) ? pEvent->pdata[offset + 1] : 255;
  uint8_t subzone = (pEvent->sizeData > offset + 2) ? pEvent->pdata[offset + 2] : 255;

  if ((255 != zone) && (255 != m_zone) && (zone != m_zone)) {
    return false;
  }
  if ((255 != subzone) && (255 != m_subzone) && (subzone != m_subzone)) {
    return false;
  }

  if ((index < m_indexOffset) || (index > m_indexOffset + 7)) {
    spdlog::debug("[vscpl2drv-parallel] Index {} is not one of the pins ({}-{}).",
                  index,
                  m_indexOffset,
                  m_indexOffset + 7);
    return false;
  }
  uint8_t bit = index - m_indexOffset;

  if (!setPin(bit, bOn)) {
    spdlog::error("[vscpl2drv-parallel] Failed to {} D{}.", bOn ? "set" : "clear", bit);
    return false;
  }

  spdlog::debug("[vscpl2drv-parallel] D{} {} (index {}), D0-D7 = 0x{:02X}.",
                bit,
                bOn ? "on" : "off",
                index,
                m_port.getValue());

  if (m_bReportState) {
    sendPinState(bit, bOn);
  }

  return true;
}

///////////////////////////////////////////////////////////////////////////////
// setPin
//

bool
CParallelDrv::setPin(uint8_t bit, bool bOn)
{
  if (bit > 7) {
    return false;
  }

  uint8_t value = m_port.getValue();
  if (bOn) {
    value |= (1 << bit);
  }
  else {
    value &= ~(1 << bit);
  }

  return m_port.write(value);
}

///////////////////////////////////////////////////////////////////////////////
// sendPinState
//

void
CParallelDrv::sendPinState(uint8_t bit, bool bOn)
{
  vscpEventEx ex;
  memset(&ex, 0, sizeof(ex));

  ex.head       = VSCP_PRIORITY_NORMAL;
  ex.vscp_class = VSCP_CLASS1_INFORMATION;
  ex.vscp_type  = bOn ? VSCP_TYPE_INFORMATION_ON : VSCP_TYPE_INFORMATION_OFF;
  memcpy(ex.GUID, m_guid.getGUID(), 16);
  ex.sizeData = 3;
  ex.data[0]  = m_indexOffset + bit;
  ex.data[1]  = m_zone;
  ex.data[2]  = m_subzone;
  vscp_setEventExToNow(&ex);

  if (VSCP_ERROR_SUCCESS != addEvent2ReceiveQueue(ex)) {
    spdlog::warn("[vscpl2drv-parallel] Failed to report the state of D{}.", bit);
  }
}

///////////////////////////////////////////////////////////////////////////////
//                           Worker thread
///////////////////////////////////////////////////////////////////////////////

//
// Events from the host show up in the send queue (m_sendQueue). TurnOn and
// TurnOff events for one of the pins set or clear it (handleEvent), and the
// new state is reported back to the host with addEvent2ReceiveQueue().
//

#ifdef WIN32
DWORD WINAPI
workerThread(LPVOID pData)
#else
void *
workerThread(void *pData)
#endif
{
  CParallelDrv *pDrv = (CParallelDrv *) pData;
  if (NULL == pDrv) {
    spdlog::error("[vscpl2drv-parallel] workerThread: Invalid CParallelDrv pointer.");
#ifdef WIN32
    return 0;
#else
    return NULL;
#endif
  }

  spdlog::info("[vscpl2drv-parallel] Worker thread started.");

  // The state of all pins, if asked for
  if (pDrv->m_bReportOnStart) {
    uint8_t value = pDrv->m_port.getValue();
    for (uint8_t bit = 0; bit < 8; bit++) {
      pDrv->sendPinState(bit, (value >> bit) & 1);
    }
  }

  while (!pDrv->m_bQuit) {

    //--------------------------------------------------------------------
    // Wait (max 100 ms) for an event from the host to send to the device
    //--------------------------------------------------------------------

    bool bEventAvailable = false;

#ifdef WIN32
    if (WaitForSingleObject(pDrv->m_semSendQueue, 100) == WAIT_OBJECT_0) {
      bEventAvailable = true;
    }
#elif defined(__linux__)
    struct timespec ts;
    if (clock_gettime(CLOCK_REALTIME, &ts) == -1) {
      continue;
    }
    ts.tv_nsec += 100000000; // 100 ms
    if (ts.tv_nsec >= 1000000000) {
      ts.tv_sec++;
      ts.tv_nsec -= 1000000000;
    }
    if (sem_timedwait(&pDrv->m_semSendQueue, &ts) == 0) {
      bEventAvailable = true;
    }
#else
    // macOS and other Unix systems - use polling approach
    for (int i = 0; i < 10; i++) { // Poll for 100 ms total (10 * 10 ms)
      if (sem_trywait(&pDrv->m_semSendQueue) == 0) {
        bEventAvailable = true;
        break;
      }
      usleep(10000); // Sleep 10 ms
    }
#endif

    if (bEventAvailable && !pDrv->m_bQuit) {

      // Get the event from the send queue
      vscpEvent *pEvent = NULL;
      pthread_mutex_lock(&pDrv->m_mutexSendQueue);
      if (!pDrv->m_sendQueue.empty()) {
        pEvent = pDrv->m_sendQueue.front();
        pDrv->m_sendQueue.pop_front();
      }
      pthread_mutex_unlock(&pDrv->m_mutexSendQueue);

      if (NULL == pEvent) {
        continue;
      }

      if (pDrv->m_bDebug) {
        std::string str;
        vscp_convertEventToString(str, pEvent);
        spdlog::debug("[vscpl2drv-parallel] Event from host: {}", str);
      }

      pDrv->handleEvent(pEvent);
      vscp_deleteEvent_v2(&pEvent);
    }
  }

  spdlog::info("[vscpl2drv-parallel] Worker thread terminated.");

#ifdef WIN32
  return 0;
#else
  return NULL;
#endif
}
