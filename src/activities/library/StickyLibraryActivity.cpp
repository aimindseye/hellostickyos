#include "StickyLibraryActivity.h"

#include <ContentVisibility.h>
#include <FsHelpers.h>
#include <HalStorage.h>
#include <LibraryBuilder.h>
#include <Memory.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <tuple>

#include "RecentBooksStore.h"
#include "hellosticky/sd_paths.h"
#include "hellosticky/reading_title.h"
#include "hellosticky/stationery_shell.h"
#include "util/BookProgress.h"
#include "util/BookmarkFile.h"
#include "util/BookmarkUtil.h"
#include "util/StringUtils.h"

namespace paper = hellosticky::stationery;
using Button = MappedInputManager::Button;
using hellosticky::bento::Box;

namespace {
constexpr const char* tabs[] = {"Opened", "Unopened", "Bookmarks"};
constexpr int rowTop = 179;
constexpr int rowPitch = 98;
constexpr size_t scanBatch = 12;

Box tabBox(int width, int tab) {
  const int available = width - 2 * paper::contentInset;
  return {paper::contentInset + available * tab / 3, 115, available * (tab + 1) / 3 - available * tab / 3 - 5, 48};
}
Box pageBox(int width, int height, bool next) {
  return {next ? width - paper::contentInset - 84 : paper::contentInset, height - 90, 84, 44};
}
}  // namespace

StickyLibraryActivity::StickyLibraryActivity(GfxRenderer& renderer, MappedInputManager& input)
    : Activity("Library", renderer, input) {}

void StickyLibraryActivity::onEnter() {
  Activity::onEnter();
  requestUpdate();
}

void StickyLibraryActivity::prepareForChild() {
  index.close();
  books.reset();
  marks.clear();
  phase = Phase::OpenIndex;
}

bool StickyLibraryActivity::readBook(uint16_t ordinal, std::string& path, std::string* title, std::string* author) {
  library::ClixRecord record{};
  if (!index.readRecord(ordinal, record) || !index.readPath(record, path) || !hellosticky::sd::isBookPath(path) ||
      !FsHelpers::hasReflowableBookExtension(path)) return false;
  if (title) {
    if (!index.readTitle(record, *title) || title->empty()) {
      *title = hellosticky::reading::displayTitle(path, "");
    }
  }
  if (author && !index.readAuthor(record, *author)) author->clear();
  return true;
}

bool StickyLibraryActivity::hasDuplicate(uint16_t ordinal, uint16_t rank, const std::string& title,
                                          const std::string& author) {
  for (const int direction : {-1, 1}) {
    for (int next = int(rank) + direction; next >= 0 && next < index.bookCount(); next += direction) {
      const auto candidate = index.ordinalForRow(library::SortOrder::TitleAsc, next);
      std::string candidatePath, candidateTitle, candidateAuthor;
      if (candidate == ordinal || !readBook(candidate, candidatePath, &candidateTitle, &candidateAuthor)) continue;
      if (StringUtils::asciiCaseCmp(candidateTitle.c_str(), title.c_str()) != 0) break;
      if (StringUtils::asciiCaseCmp(candidateAuthor.c_str(), author.c_str()) == 0) return true;
    }
  }
  return false;
}

void StickyLibraryActivity::prepareIndex() {
  bool open = index.open(library::libraryIndexPath());
  const bool changed = open && !indexChecked &&
                       library::checkLibraryCard(index.header()) == library::CardCheck::Changed;
  if (!open || changed || library::isLibraryIndexDirty() || !index.header().metadataEnabled ||
      index.header().reserved[0] != content::VISIBILITY_VERSION ||
      index.header().reserved[2] != library::CLIX_TEXT_TITLE_VERSION) {
    index.close();
    library::BuildStats stats;
    open = library::buildLibraryIndex("/", stats, true) && index.open(library::libraryIndexPath());
  }
  indexChecked = open;
  if (open) {
    index.cacheForBrowsing([] { delay(1); }, library::libraryContentRevision());
    books = makeUniqueNoThrow<Book[]>(std::max<int>(1, index.bookCount()));
  }
  phase = books ? Phase::Books : Phase::Failed;
  nextBook = 0;
  bookCount = 0;
  openedCount = 0;
  nextBookmarkBook = 0;
  bookmarksReady = false;
  marks.clear();
}

void StickyLibraryActivity::scanBooks() {
  for (size_t n = 0; n < scanBatch && nextBook < index.bookCount(); ++n) {
    const auto ordinal = index.ordinalForRow(library::SortOrder::TitleAsc, nextBook++);
    std::string path;
    if (ordinal == UINT16_MAX || !readBook(ordinal, path) || !Storage.exists(path.c_str())) continue;
    const auto& recent = RECENT_BOOKS.getBooks();
    const auto found = std::find_if(recent.begin(), recent.end(), [&](const auto& row) { return row.path == path; });
    const auto rank = static_cast<uint16_t>(recent.end() - found);
    books[bookCount++] = {ordinal, rank, static_cast<uint16_t>(nextBook - 1), hellosticky::reading::openState(path)};
  }
  if (nextBook < index.bookCount()) return;
  std::sort(books.get(), books.get() + bookCount, [](const Book& a, const Book& b) {
    if (a.opened() != b.opened()) return a.opened();
    if (!a.opened()) return a.titleRank < b.titleRank;
    const auto aRecency = std::tie(a.state.sequence, a.recentRank, a.state.modified);
    const auto bRecency = std::tie(b.state.sequence, b.recentRank, b.state.modified);
    return aRecency != bRecency ? aRecency > bRecency : a.titleRank < b.titleRank;
  });
  openedCount = std::find_if(books.get(), books.get() + bookCount, [](const Book& book) { return !book.opened(); }) -
                books.get();
  phase = index.ioFailed() ? Phase::Failed : Phase::Ready;
  if (firstVisit) {
    tab = openedCount ? Tab::Opened : Tab::Unopened;
    firstVisit = false;
  }
}

void StickyLibraryActivity::scanBookmarks() {
  size_t scanned = 0;
  while (scanned++ < scanBatch && nextBookmarkBook < index.bookCount()) {
    const auto ordinal = index.ordinalForRow(library::SortOrder::TitleAsc, nextBookmarkBook++);
    std::string path;
    if (ordinal == UINT16_MAX || !readBook(ordinal, path) || !Storage.exists(path.c_str())) continue;
    const auto file = BookmarkUtil::getBookmarkPath(path);
    if (!Storage.exists(file.c_str()) && !Storage.exists((file + ".tmp").c_str())) continue;
    std::vector<BookmarkEntry> entries;
    if (!BookmarkFile::load(path, entries)) continue;
    for (size_t n = 0; n < entries.size() && n < UINT16_MAX; ++n) marks.push_back({ordinal, uint16_t(n)});
  }
  bookmarksReady = nextBookmarkBook >= index.bookCount();
}

int StickyLibraryActivity::count() const {
  if (phase != Phase::Ready) return 0;
  switch (tab) {
    case Tab::Opened: return openedCount;
    case Tab::Unopened: return static_cast<int>(bookCount) - openedCount;
    case Tab::Bookmarks: return bookmarksReady ? static_cast<int>(marks.size()) : 0;
  }
  return 0;
}

int StickyLibraryActivity::pageSize() const {
  return std::max(1, (renderer.getScreenHeight() - rowTop - 104) / rowPitch);
}

uint32_t StickyLibraryActivity::surfaceMeaning() const {
  const int each = pageSize();
  const auto index = std::clamp(selections[static_cast<int>(tab)], 0, std::max(0, count() - 1));
  return 1u + uint32_t(index / each) * 32u + uint32_t(tab) * 8u +
         uint32_t(phase) * 2u + uint32_t(bookmarksReady);
}

void StickyLibraryActivity::switchTab(Tab next) {
  tab = next;
  missingTitle.clear();
  requestUpdate();
}

void StickyLibraryActivity::openRow(int row) {
  RenderLock lock(*this);
  if (row < 0 || row >= count()) return;
  const auto bookIndex = row + (tab == Tab::Unopened ? openedCount : 0);
  const uint16_t ordinal = tab == Tab::Bookmarks ? marks[row].ordinal : books[bookIndex].ordinal;
  std::string path, title;
  if (!readBook(ordinal, path, &title) || !Storage.exists(path.c_str())) {
    missingTitle = "This book is missing from the SD card.";
    requestUpdate();
    return;
  }
  std::optional<BookmarkEntry> bookmark;
  if (tab == Tab::Bookmarks) {
    std::vector<BookmarkEntry> entries;
    const auto at = marks[row].index;
    if (!BookmarkFile::load(path, entries) || at >= entries.size()) {
      marks.clear();
      nextBookmarkBook = 0;
      bookmarksReady = false;
      requestUpdate();
      return;
    }
    bookmark = std::move(entries[at]);
  }
  selection() = row;
  lock.unlock();
  activityManager.goToReader(std::move(path), false, ReaderOrigin::Library, std::move(bookmark));
}

void StickyLibraryActivity::loop() {
  if (!surfaceRevealed()) return;
  if (mappedInput.wasReleased(Button::Back) || mappedInput.wasBackGesture()) {
    activityManager.goHome();
    return;
  }
  int x = 0, y = 0;
  const bool tapped = mappedInput.wasScreenTapped(x, y);
  if (tapped && paper::homeBox(renderer.getScreenWidth()).contains(x, y)) {
    activityManager.goHome();
    return;
  }

  std::optional<int> open;
  {
    RenderLock lock(*this);
    if (phase == Phase::OpenIndex) {
      prepareIndex();
      requestUpdate();
      return;
    }
    if (phase == Phase::Books) {
      scanBooks();
      if (phase != Phase::Books) requestUpdate();
      return;
    }
    const int width = renderer.getScreenWidth(), height = renderer.getScreenHeight();
    if (tapped) {
      for (int n = 0; n < 3; ++n) {
        if (tabBox(width, n).contains(x, y)) {
          switchTab(static_cast<Tab>(n));
          return;
        }
      }
    }
    if (tab == Tab::Bookmarks && !bookmarksReady && phase == Phase::Ready) {
      scanBookmarks();
      if (bookmarksReady) requestUpdate();
      return;
    }
    const int total = count();
    const int perPage = pageSize();
    selection() = std::clamp(selection(), 0, std::max(0, total - 1));
    const int first = selection() / perPage * perPage;
    int shift = 0;
    const auto swipe = mappedInput.wasSwipe();
    if ((tapped && pageBox(width, height, true).contains(x, y)) || swipe == MappedInputManager::SwipeDir::Up)
      shift = perPage;
    else if ((tapped && pageBox(width, height, false).contains(x, y)) || swipe == MappedInputManager::SwipeDir::Down)
      shift = -perPage;
    else if (mappedInput.wasReleased(Button::Down))
      shift = 1;
    else if (mappedInput.wasReleased(Button::Up))
      shift = -1;
    else if (mappedInput.wasReleased(Button::Left) || mappedInput.wasReleased(Button::Right)) {
      switchTab(static_cast<Tab>((static_cast<int>(tab) + (mappedInput.wasReleased(Button::Right) ? 1 : 2)) % 3));
      return;
    } else if (tapped && x >= paper::contentInset && x < width - paper::contentInset && y >= rowTop &&
               y < rowTop + perPage * rowPitch && (y - rowTop) % rowPitch < rowPitch - 8) {
      open = first + (y - rowTop) / rowPitch;
    } else if (mappedInput.wasReleased(Button::Confirm)) {
      open = selection();
    }
    if (shift) {
      selection() = std::clamp(selection() + shift, 0, std::max(0, total - 1));
      requestUpdate();
    }
  }
  if (open) openRow(*open);
}

void StickyLibraryActivity::render(RenderLock&&) {
  renderer.clearScreen();
  paper::header(renderer, "Library");
  const int width = renderer.getScreenWidth(), height = renderer.getScreenHeight();
  for (int n = 0; n < 3; ++n) paper::button(renderer, tabBox(width, n), tabs[n], n == static_cast<int>(tab));
  const int total = count();
  const int cursor = std::clamp(selection(), 0, std::max(0, total - 1));
  const int perPage = pageSize(), first = cursor / perPage * perPage;
  const int edge = paper::contentInset, rowWidth = width - 2 * edge;
  if (!total) {
    const char* message = "Loading books…";
    if (phase == Phase::Failed) message = "Could not read books from the SD card.";
    else if (phase == Phase::Ready) {
      if (tab == Tab::Opened) message = "Books you open will appear here.";
      if (tab == Tab::Unopened) message = bookCount ? "You’ve opened every book." : "No books on the SD card.";
      if (tab == Tab::Bookmarks) message = bookmarksReady ? "No bookmarks yet." : "Loading bookmarks…";
    }
    renderer.drawCenteredText(UI_12_FONT_ID, rowTop + 18, message);
  }

  std::vector<BookmarkEntry> entries;
  uint16_t markBook = UINT16_MAX;
  for (int n = first; n < std::min(total, first + perPage); ++n) {
    std::string path, title, author, status, groupTitle, edition;
    const bool bookmarked = tab == Tab::Bookmarks;
    const auto* book = bookmarked ? nullptr : &books[n + (tab == Tab::Unopened ? openedCount : 0)];
    const auto ordinal = bookmarked ? marks[n].ordinal : book->ordinal;
    if (!readBook(ordinal, path, &title, &author)) continue;
    if (book && hasDuplicate(ordinal, book->titleRank, title, author)) {
      const auto rootLength = std::strlen(hellosticky::sd::books());
      edition = path.substr(rootLength + 1);
    }
    int percent = -1;
    if (bookmarked) {
      if (ordinal != markBook) {
        BookmarkFile::load(path, entries);
        markBook = ordinal;
      }
      if (marks[n].index >= entries.size()) continue;
      const auto& mark = entries[marks[n].index];
      if (n == first || marks[n - 1].ordinal != ordinal) groupTitle = title;
      if (mark.computedChapterPageCount)
        author = "Page " + std::to_string(int(mark.computedChapterProgress) + 1) + "  ·  ";
      else
        author.clear();
      if (std::isfinite(mark.percentage)) {
        author += std::to_string(int(std::clamp(mark.percentage, 0.0f, 1.0f) * 100 + 0.5f)) + "% read";
      }
      title = !mark.name.empty() ? mark.name : !mark.summary.empty() ? mark.summary : "Bookmark";
    } else if (tab == Tab::Opened) {
      percent = loadBookProgress(path);
      status = percent < 0 ? "Progress unavailable" : percent == 0 ? "Just started" :
               percent == 100 ? "Finished" : std::to_string(percent) + "% read";
    }
    const int y = rowTop + (n - first) * rowPitch;
    const auto bold = EpdFontFamily::BOLD;
    const int labelWidth = rowWidth - 46;
    const int statusRight = width - edge - 32;
    const auto statusLabel = renderer.truncatedText(paper::labelFont, status.c_str(), labelWidth / 2, bold);
    const int statusWidth = renderer.getTextWidth(paper::labelFont, statusLabel.c_str(), bold);
    const int authorWidth = labelWidth - (statusWidth > 0 ? statusWidth + 10 : 0);
    const int nameFont = groupTitle.empty() ? paper::fittingTitleFont(renderer, title.c_str(), labelWidth)
                                           : paper::labelFont;
    renderer.drawRoundedRect(edge, y, rowWidth, rowPitch - 8, mappedInput.hasTouch() || n != cursor ? 1 : 3, 9, true);
    const auto name = renderer.truncatedText(nameFont, title.c_str(), labelWidth, bold);
    const auto detail = renderer.truncatedText(paper::labelFont, author.c_str(), authorWidth);
    if (!groupTitle.empty()) {
      const auto group = renderer.truncatedText(SMALL_FONT_ID, groupTitle.c_str(), labelWidth);
      renderer.drawText(SMALL_FONT_ID, edge + 14, y + 7, group.c_str());
    }
    renderer.drawText(nameFont, edge + 14, y + (groupTitle.empty() ? 10 : 29), name.c_str(), true, bold);
    renderer.drawText(paper::labelFont, edge + 14, y + (!edition.empty() ? 38 : groupTitle.empty() ? 44 : 56),
                      detail.c_str());
    if (!edition.empty()) {
      const auto subtitle = renderer.truncatedText(SMALL_FONT_ID, edition.c_str(), labelWidth);
      renderer.drawText(SMALL_FONT_ID, edge + 14, y + 65, subtitle.c_str());
    }
    renderer.drawText(paper::labelFont, width - edge - 22, y + 32, "›", true, bold);
    if (!statusLabel.empty()) {
      renderer.drawText(paper::labelFont, statusRight - statusWidth, y + 44, statusLabel.c_str(), true, bold);
      if (percent >= 0) {
        const int meterX = statusRight - 73;
        renderer.drawRoundedRect(meterX, y + 72, 73, 8, 1, 4, true);
        if (percent > 0) renderer.fillRect(meterX + 2, y + 74, std::max(1, 69 * percent / 100), 4, true);
      }
    }
  }
  if (!missingTitle.empty()) renderer.drawCenteredText(UI_12_FONT_ID, height - 122, missingTitle.c_str());
  if (first > 0) paper::button(renderer, pageBox(width, height, false), "‹ Prev");
  if (first + perPage < total) paper::button(renderer, pageBox(width, height, true), "Next ›");
  renderer.displayBuffer();
}
