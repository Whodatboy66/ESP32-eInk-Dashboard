#include "RtcSnapshotStore.h"

#include <Arduino.h>
#include <esp_system.h>

#include <memory>
#include <new>

#include "../../configure.h"
#include "../personal/UserStore.h"
#include "Logger.h"
#include "RtcSnapshot.h"

// The linker's bounds of the RTC_DATA_ATTR variables (sections.ld of the core).
extern "C" uint8_t _rtc_data_start[], _rtc_data_end[];

static size_t rtcDataSize() { return (size_t)(_rtc_data_end - _rtc_data_start); }

bool rtcSnapshotSave() {
  const size_t n = rtcDataSize();
  std::unique_ptr<uint8_t[]> buf(new (std::nothrow) uint8_t[rtcsnap::fileSize(n)]);
  if (!buf) return false;
  const size_t len = rtcsnap::pack(_rtc_data_start, n, FW_BUILD, buf.get(), rtcsnap::fileSize(n));
  const bool ok = len && writeUserFile(rtcsnap::FILE_PATH, reinterpret_cast<const char*>(buf.get()), len);
  logPrintf("[Restart] sleep memory %s (%u bytes)\n", ok ? "saved" : "NOT saved", (unsigned)n);
  return ok;
}

bool rtcSnapshotRestore(bool intoSetup) {
  if (!userFileExists(rtcsnap::FILE_PATH)) return false;
  if (!intoSetup || esp_reset_reason() != ESP_RST_SW) {  // a leftover (power cut, crash, setup ended): unused
    removeUserFile(rtcsnap::FILE_PATH);
    return false;
  }
  const size_t n = rtcDataSize();
  std::unique_ptr<uint8_t[]> buf(new (std::nothrow) uint8_t[rtcsnap::fileSize(n) + 1]);  // + 1: readUserFile's end byte
  const size_t len = buf ? readUserFile(rtcsnap::FILE_PATH, reinterpret_cast<char*>(buf.get()), rtcsnap::fileSize(n) + 1) : 0;
  removeUserFile(rtcsnap::FILE_PATH);  // used once: a later reset starts from scratch
  const uint8_t* data = nullptr;
  const bool ok = rtcsnap::unpack(buf.get(), len, FW_BUILD, n, &data);
  if (ok) memcpy(_rtc_data_start, data, n);
  logPrintf("[Restart] sleep memory %s\n", ok ? "restored" : "not restored (other build or damaged)");
  return ok;
}
