#pragma once

#include <LibraryIndexFile.h>

#include <array>
#include <optional>
#include <vector>

#include "activities/Activity.h"
#include "hellosticky/reading_history.h"

class StickyLibraryActivity final : public Activity {
 public:
  StickyLibraryActivity(GfxRenderer& renderer, MappedInputManager& input);
  bool drawsOwnStationeryFrame() const override { return true; }
  uint32_t surfaceMeaning() const override;
  void onEnter() override;
  void loop() override;
  void prepareForChild() override;
  void render(RenderLock&&) override;

 private:
  enum class Tab : uint8_t { Opened, Unopened, Bookmarks };
  enum class Phase : uint8_t { OpenIndex, Books, Ready, Failed };
  struct Book {
    uint16_t ordinal = 0;
    uint16_t recentRank = 0;
    uint16_t titleRank = 0;
    hellosticky::reading::OpenState state;
    bool opened() const { return state.sequence || state.hasProgress || recentRank; }
  };
  struct Mark {
    uint16_t ordinal;
    uint16_t index;
  };

  bool readBook(uint16_t ordinal, std::string& path, std::string* title = nullptr,
                std::string* author = nullptr);
  bool hasDuplicate(uint16_t ordinal, uint16_t titleRank, const std::string& title, const std::string& author);
  void prepareIndex();
  void scanBooks();
  void scanBookmarks();
  void openRow(int row);
  void switchTab(Tab next);
  int count() const;
  int pageSize() const;
  int& selection() { return selections[static_cast<int>(tab)]; }

  library::LibraryIndexFile index;
  Phase phase = Phase::OpenIndex;
  std::unique_ptr<Book[]> books;
  size_t bookCount = 0;
  int openedCount = 0;
  uint16_t nextBook = 0;
  size_t nextBookmarkBook = 0;
  bool bookmarksReady = false;
  bool firstVisit = true;
  bool indexChecked = false;
  Tab tab = Tab::Unopened;
  std::array<int, 3> selections{};
  std::vector<Mark> marks;
  std::string missingTitle;
};
