#include "sd_paths.h"

#include <FsHelpers.h>
#include <HalStorage.h>
#include <Logging.h>

#include <array>
#include <utility>

namespace hellosticky::sd {
namespace {

constexpr std::array<std::string_view, 3> roots{"/sd", "", "/sd/sd"};
constexpr char petFolder[] = "/apps/pet-v2";

struct Paths {
  std::string books = "/sd/books";
  std::string decks = "/sd/decks";
  std::string tutor = "/sd/tutor/grade6";
  std::string vocabulary = "/sd/dicts/grade6_vocab.txt";
  std::string parentConfig = "/sd/config/parent.json";
  std::string pet = "/sd/apps/pet-v2";
};

Paths paths;

template <typename Match>
std::string selectPath(std::string_view suffix, Match matches) {
  for (const auto root : roots) {
    auto candidate = std::string(root).append(suffix);
    if (matches(candidate.c_str())) return candidate;
  }
  return std::string(roots.front()).append(suffix);
}

bool readableFile(const char* path) {
  auto file = Storage.open(path);
  return file && !file.isDirectory() && file.size() > 0;
}

template <typename Match>
bool hasContent(HalFile dir, Match matches, unsigned depth = 0) {
  if (!dir || !dir.isDirectory()) return false;
  for (auto file = dir.openNextFile(); file; file = dir.openNextFile()) {
    char name[256]{};
    file.getName(name, sizeof(name));
    if (name[0] == '\0' || name[0] == '.') continue;
    if (file.isDirectory()) {
      if (depth != 0 && hasContent(std::move(file), matches, depth - 1)) return true;
    } else if (matches(std::string_view(name))) {
      return true;
    }
  }
  return false;
}

bool deckFile(std::string_view name) {
  for (const char* ext : {".tsv", ".csv", ".txt", ".apkg", ".colpkg", ".anki2", ".anki21", ".dat"}) {
    if (FsHelpers::checkFileExtension(name, ext)) return true;
  }
  return false;
}

bool hasPetPack(const char* dir) {
  for (const char* name : {"graphics.bin", "home.bin", "habitat.bin", "breathing.bin", "farewell.bin", "collection.bin"}) {
    if (!readableFile((std::string(dir) + "/" + name).c_str())) return false;
  }
  return true;
}

}  // namespace

void detectLayout() {
  paths.books = selectPath("/books", [](const char* dir) {
    return hasContent(Storage.open(dir), FsHelpers::hasReflowableBookExtension, 4);
  });
  paths.decks = selectPath("/decks", [](const char* dir) { return hasContent(Storage.open(dir), deckFile, 3); });
  paths.tutor = selectPath("/tutor/grade6", [](const char* dir) {
    return hasContent(Storage.open(dir), [](std::string_view name) {
      return name != "manifest.json" && FsHelpers::checkFileExtension(name, ".json");
    });
  });
  paths.vocabulary = selectPath("/dicts/grade6_vocab.txt", readableFile);
  paths.parentConfig = selectPath("/config/parent.json", [](const char* path) {
    return Storage.exists(path) || readableFile((std::string(path) + ".bak").c_str());
  });
  paths.pet = selectPath(petFolder, hasPetPack);
  LOG_INF("HK", "SD paths: books=%s decks=%s tutor=%s config=%s pet=%s", books(), decks(), tutor(), parentConfig(),
          paths.pet.c_str());
}

const char* books() { return paths.books.c_str(); }
const char* decks() { return paths.decks.c_str(); }
const char* tutor() { return paths.tutor.c_str(); }
const char* vocabulary() { return paths.vocabulary.c_str(); }
const char* parentConfig() { return paths.parentConfig.c_str(); }

std::string petAssetPath(std::string_view filename) {
  filename.remove_prefix(filename.find_last_of('/') + 1);
  return (paths.pet + "/").append(filename);
}

bool isBookPath(std::string_view path) {
  return path.starts_with(paths.books) && path.size() > paths.books.size() && path[paths.books.size()] == '/';
}

}  // namespace hellosticky::sd
