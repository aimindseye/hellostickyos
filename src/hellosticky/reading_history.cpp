#include "hellosticky/reading_history.h"

#include <FsHelpers.h>
#include <HalStorage.h>
#include <Logging.h>

#include <functional>

namespace hellosticky::reading {
namespace {

std::string cacheDirectory(const std::string& path) {
  const auto hash = static_cast<unsigned long>(std::hash<std::string>{}(path));
  return "/.crosspoint/" + std::string(FsHelpers::hasXtcExtension(path) ? "xtc_" : "epub_") + std::to_string(hash);
}

uint32_t readSequence(const std::string& path) {
  auto file = Storage.open(path.c_str());
  uint8_t bytes[4]{};
  if (!file || file.fileSize() != sizeof(bytes) ||
      file.read(bytes, sizeof(bytes)) != sizeof(bytes)) return 0;
  return uint32_t(bytes[0]) | uint32_t(bytes[1]) << 8 | uint32_t(bytes[2]) << 16 | uint32_t(bytes[3]) << 24;
}

}  // namespace

OpenState openState(const std::string& path) {
  const auto directory = cacheDirectory(path);
  OpenState state;
  const auto marker = directory + "/opened.bin";
  state.sequence = readSequence(marker);
  if (!state.sequence) state.sequence = readSequence(marker + ".tmp");
  if (!state.sequence) {
    // Older devices have no marker, and a position at page zero is valid.
    const auto progress = directory + "/progress.bin";
    auto file = Storage.open(progress.c_str());
    if (file) {
      const auto size = file.fileSize();
      state.hasProgress = size == 4 || size == 6 || size == 10;
      state.modified = file.modificationTime();
    }
  }
  return state;
}

void recordOpen(const std::string& path, uint32_t sequence) {
  const auto marker = cacheDirectory(path) + "/opened.bin";
  const auto temporary = marker + ".tmp";
  {
    HalFile file;
    if (!Storage.openFileForWrite("READ", temporary, file)) return;
    const uint8_t bytes[] = {uint8_t(sequence), uint8_t(sequence >> 8), uint8_t(sequence >> 16),
                             uint8_t(sequence >> 24)};
    if (file.write(bytes, sizeof(bytes)) != sizeof(bytes)) return;
    file.flush();
  }
  if (!Storage.replaceFile(temporary.c_str(), marker.c_str())) LOG_ERR("READ", "Could not commit opened marker");
}

}  // namespace hellosticky::reading
