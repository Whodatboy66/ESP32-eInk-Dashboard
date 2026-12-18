#pragma once
// Release manifest (manifest.json, written by the CI release job, see docs/OTA_UPDATES.md):
//
//   {"schema": 1, "build": 104, "version": "1.0", "min_build": 0, "tag": "firmware-.104",
//    "notes": ["What's new, up to 3 lines"],
//    "files": {"esp32c6_firebeetle": {"name": "ESP32C6-FireBeetle.bin", "size": 1359040,
//                                     "sha256": "<64 hex digits>", "display": "bw750",
//                                     "config_schema": 1}, ...}}
//
// Only the entry for this board variant is read. The manifest is signed (manifest.sig, see
// Signature.h); it is parsed only after the signature check.

#include <ArduinoJson.h>
#include <cstdint>
#include <cstring>

#include "UpdatePolicy.h"

namespace ota {

constexpr int MANIFEST_SCHEMA = 1;
constexpr int MAX_NOTES = 3;
constexpr size_t NOTE_LEN = 72;  // bytes per "What's new" line (about one screen width)

struct Manifest {
  uint32_t build = 0;
  uint32_t minBuild = 0;
  char version[16] = "";
  char tag[64] = "";
  char notes[MAX_NOTES][NOTE_LEN] = {};
  uint8_t noteCount = 0;
  bool hasFile = false;  // the release has a file for this variant
  char fileName[64] = "";
  uint32_t fileSize = 0;
  char sha256[65] = "";
  char fileDisplay[16] = "";      // display the file is built for (FW_DISPLAY)
  uint32_t fileConfigSchema = 0;  // settings schema of the new firmware (FW_CONFIG_SCHEMA)
};

// What the running firmware is (FW_BUILD, FW_DISPLAY, FW_CONFIG_SCHEMA).
struct DeviceIds {
  uint32_t build;
  const char* displayId;  // not "display": EpaperDriver.h defines a macro of that name
  uint32_t configSchema;
};

enum class ManifestError : uint8_t {
  None,
  BadJson,       // not JSON / too large
  BadSchema,     // a manifest format this firmware doesn't know
  MissingField,  // build, version or a safe tag missing
  BadFile        // the entry for this variant is incomplete or unsafe
};

inline void copyField(char* dst, size_t cap, const char* src) {
  if (!src) src = "";
  std::strncpy(dst, src, cap - 1);
  dst[cap - 1] = '\0';
}

inline ManifestError parseManifest(const char* json, size_t len, const char* variant, Manifest& out) {
  out = Manifest{};
  JsonDocument doc;
  if (deserializeJson(doc, json, len)) return ManifestError::BadJson;
  if (!doc.is<JsonObject>()) return ManifestError::BadJson;
  if ((doc["schema"] | 0) != MANIFEST_SCHEMA) return ManifestError::BadSchema;

  if (!doc["build"].is<uint32_t>() || !doc["version"].is<const char*>() ||
      !doc["tag"].is<const char*>() || !isSafeName(doc["tag"].as<const char*>())) {
    return ManifestError::MissingField;
  }
  out.build = doc["build"].as<uint32_t>();
  out.minBuild = doc["min_build"] | 0u;
  copyField(out.version, sizeof(out.version), doc["version"].as<const char*>());
  copyField(out.tag, sizeof(out.tag), doc["tag"].as<const char*>());

  for (JsonVariantConst note : doc["notes"].as<JsonArrayConst>()) {
    if (out.noteCount >= MAX_NOTES) break;
    if (!note.is<const char*>()) continue;
    sanitizeNote(note.as<const char*>(), out.notes[out.noteCount], NOTE_LEN);
    if (out.notes[out.noteCount][0]) out.noteCount++;
  }

  JsonObjectConst file = doc["files"][variant];
  if (file.isNull()) return ManifestError::None;  // nothing for this board
  const char* name = file["name"] | "";
  const char* sha = file["sha256"] | "";
  uint32_t size = file["size"] | 0u;
  const char* displayId = file["display"] | "";
  if (!isSafeName(name) || !isSha256Hex(sha) || size == 0) return ManifestError::BadFile;
  if (!isSafeName(displayId) || std::strlen(displayId) >= sizeof(out.fileDisplay) ||
      !file["config_schema"].is<uint32_t>()) {
    return ManifestError::BadFile;
  }
  copyField(out.fileDisplay, sizeof(out.fileDisplay), displayId);
  out.fileConfigSchema = file["config_schema"].as<uint32_t>();
  out.hasFile = true;
  copyField(out.fileName, sizeof(out.fileName), name);
  copyField(out.sha256, sizeof(out.sha256), sha);
  out.fileSize = size;
  return ManifestError::None;
}

// Can this device install the release? Adds the display and settings-schema checks to
// availability(): the new firmware must be built for this display and able to read (or migrate)
// this device's settings.
inline Availability availabilityFor(const Manifest& m, const DeviceIds& d) {
  Availability a = availability(m.build, m.minBuild, m.hasFile, d.build);
  if (a != Availability::Newer) return a;
  if (std::strcmp(m.fileDisplay, d.displayId) != 0) return Availability::WrongDisplay;
  if (m.fileConfigSchema < d.configSchema) return Availability::IncompatibleSettings;
  return Availability::Newer;
}

}  // namespace ota
