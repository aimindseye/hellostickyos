#include "HomeActivity.h"
#include "hellosticky/sd_paths.h"
#include "../../apps_local/library/LibraryPreferences.h"
#include "../../util/LibrarySync.h"

#include <Bitmap.h>
#include <ContentVisibility.h>
#include <Epub.h>
#include <FsHelpers.h>
#include <GfxRenderer.h>
#include <HalDisplay.h>
#include <HalPowerManager.h>
#include <HalStorage.h>
#include <I18n.h>
#include <LibraryBuilder.h>
#include <LibraryIndexFile.h>
#include <Memory.h>
#include <PaintClock.h>
#include <Utf8.h>
#include <Xtc.h>

#include <algorithm>
#include <cstring>
#include <ctime>
#include <vector>

#include "../../apps_local/Shelf.h"  // fork-local seam
#include "../../apps_local/home/CoverSceneCache.h"
#include "../../apps_local/home/HomeShelfOrder.h"
#include "../../apps_local/home/ShelfCatalogCache.h"
#include "../../apps_local/library/LibraryControls.h"
#include "../../apps_local/library/LibraryLoadingNotice.h"
#include "../../apps_local/reading/ReadingStatsActivity.h"
#include "../../apps_local/ui/PixelMenuTheme.h"
#include "CrossPointSettings.h"
#include "CrossPointState.h"
#include "HapticFeedback.h"
#include "MappedInputManager.h"
#include "OpdsServerStore.h"
#include "RecentBooksStore.h"
#include "activities/util/ConfirmationActivity.h"
#include "activities/settings/WhatsNewActivity.h"
#include "apps_local/home/CoverLoadingNotice.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "hellosticky/hk_home_bento.h"
#include "hellosticky/games_lock.h"
#include "hellosticky/study_gate.h"
#include "hellosticky/hk_screens.h"
#include "hellosticky/hk_study_tutor.h"
#include "util/BookCacheUtils.h"
#include "util/BookProgress.h"

namespace {
homeui::ShelfCatalogCache shelfCatalog;
bool availableRecent(const RecentBook& book) {
  if (!hellosticky::sd::isBookPath(book.path) || content::hiddenContent(book.path)) return false;
  if (shelfCatalog.matches(library::libraryContentRevision(), homecover::sceneRevision(),
                           SETTINGS.libraryUseMetadata != 0, 0) &&
      shelfCatalog.contains(book.path))
    return true;
  const bool present = !RecentBooksStore::isMissing(book);
  if (present && shelfCatalog.matches(library::libraryContentRevision(), homecover::sceneRevision(),
                                      SETTINGS.libraryUseMetadata != 0, 0))
    shelfCatalog.rememberPresent(library::clixPathHash(book.path.c_str(), book.path.size()), book.path);
  return present;
}

}  // namespace

int HomeActivity::getMenuItemCount() const {
  // The persisted registry defines the same rows for drawing and activation.
  int count =
      SETTINGS.homeLayout == CrossPointSettings::HOME_BOOX ? homeui::kPiccoActions : homemenu::count(hasLibrarySlot());
  if (!recentBooks.empty()) {
    count += displayBookCount();
  }
  return count;
}

void HomeActivity::loadRecentBooks(int maxBooks) {
  recentBooks.clear();
  const auto& books = RECENT_BOOKS.getBooks();
  if (!coverGridUi) {
    recentBooks.reserve(1);
    recentBookCount = 0;
    recentBookIndex = 0;
    const int limit = std::clamp(int(SETTINGS.homeRecentBookCount), 1, RecentBooksStore::MAX_RECENT_BOOKS);
    for (size_t n = 0; n < books.size() && recentBookCount < limit; ++n) {
      if (availableRecent(books[n]) && libraryui::acceptsFormat(books[n].path, SETTINGS.libraryFileTypes)) {
        recentSourceIndices[recentBookCount++] = static_cast<int>(n);
      }
    }
    if (recentBookCount) {
      recentBooks.push_back(books[recentSourceIndices[0]]);
    } else {
      library::LibraryIndexFile index;
      if (index.open(library::libraryIndexPath())) {
        library::ClixRecord record;
        for (uint16_t row = 0; row < index.bookCount(); ++row) {
          uint16_t ordinal = index.ordinalForRow(library::SortOrder::RecentDesc, row);
          if (ordinal == 0xFFFF || !index.readRecord(ordinal, record)) break;
          std::string path;
          if (!index.readPath(record, path) || !hellosticky::sd::isBookPath(path)) continue;
          if (!libraryui::acceptsFormat(path, SETTINGS.libraryFileTypes)) continue;
          RecentBook book;
          book.path = std::move(path);
          if (!index.readTitle(record, book.title) && !index.readName(record, book.title)) continue;
          index.readAuthor(record, book.author);
          if (FsHelpers::hasEpubExtension(book.path)) {
            auto epub = makeUniqueNoThrow<Epub>(book.path, "/.crosspoint");
            if (epub) book.coverBmpPath = epub->getThumbBmpPath();
          } else if (FsHelpers::hasXtcExtension(book.path)) {
            auto xtc = makeUniqueNoThrow<Xtc>(book.path, "/.crosspoint", SETTINGS.xtcCoverRotation != 0);
            if (xtc) book.coverBmpPath = xtc->getThumbBmpPath();
          }
          recentBooks.push_back(std::move(book));
          break;
        }
      }
    }
    return;
  }
  recentBooks.reserve(coverGridUi ? maxBooks : std::min(static_cast<int>(books.size()), maxBooks));

  for (const RecentBook& book : books) {
    if (recentBooks.size() >= maxBooks) {
      break;
    }

    // Skip if file no longer exists
    if (!availableRecent(book)) {
      continue;
    }
    if (!libraryui::acceptsFormat(book.path, SETTINGS.libraryFileTypes)) {
      continue;
    }
    recentBooks.push_back(book);
  }
}

void HomeActivity::loadShelfPage() {
  const auto started = millis();
  const int pageSize = renderer.getScreenWidth() > renderer.getScreenHeight() ? 3 : 6;
  shelfPageSize = pageSize;
  const int requestedPages = std::clamp(int(SETTINGS.homeRecentBookCount), 1, 10);
  const int shelfLimit = requestedPages * pageSize;
  struct Reader {
    library::LibraryIndexFile index;
    library::ClixRecord record;
    homeui::ShelfOrder order;
  };
  auto reader = makeUniqueNoThrow<Reader>();
  if (!reader) {
    LOG_ERR("HOME", "OOM: shelf index reader");
    return;
  }
  const bool dirty = library::isLibraryIndexDirty();
  bool catalogReady = !dirty && shelfCatalog.matches(library::libraryContentRevision(), homecover::sceneRevision(),
                                                     SETTINGS.libraryUseMetadata != 0, shelfLimit);
  const bool catalogHit = catalogReady;
  bool opened = false;
  if (!catalogReady) {
    opened = reader->index.open(library::libraryIndexPath());
    bool rebuild = !opened || library::isLibraryIndexDirty() ||
                   reader->index.header().metadataEnabled != (SETTINGS.libraryUseMetadata != 0) ||
                   reader->index.header().reserved[0] != content::VISIBILITY_VERSION;
    static bool cardChecked = false;
    if (opened && !rebuild && !cardChecked) {
      const auto result = library::checkLibraryCard(reader->index.header());
      rebuild = result == library::CardCheck::Changed;
      cardChecked = result == library::CardCheck::Unchanged;
    }
    if (rebuild) {
      reader->index.close();
      GUI.drawLoadingScreen(renderer, tr(STR_LIBRARY_INITIAL_INDEX));
      library::BuildStats stats;
      if (library::buildLibraryIndex("/", stats, SETTINGS.libraryUseMetadata != 0)) cardChecked = true;
      opened = reader->index.open(library::libraryIndexPath());
    }
    if (opened && shelfCatalog.begin(library::libraryContentRevision(), homecover::sceneRevision(),
                                     SETTINGS.libraryUseMetadata != 0, shelfLimit)) {
      bool complete = true;
      for (uint16_t row = 0; row < reader->index.bookCount() && row < shelfLimit; ++row) {
        const auto ordinal = reader->index.ordinalForRow(library::SortOrder::DateAddedDesc, row);
        uint64_t hash = 0;
        if (!reader->index.readRecord(ordinal, reader->record) || !reader->index.readPathHash(reader->record, hash) ||
            !shelfCatalog.append(ordinal, hash)) {
          complete = false;
          break;
        }
        if ((row & 7) == 0) delay(0);
      }
      if (complete) {
        shelfCatalog.finish();
        catalogReady = true;
      } else
        shelfCatalog.invalidate();
    } else if (opened) {
      LOG_ERR("HOME", "PSRAM shelf catalog unavailable; using the index directly");
    }
  }
  const auto& recents = RECENT_BOOKS.getBooks();
  for (size_t n = 0; n < recents.size() && reader->order.count < shelfLimit; ++n) {
    const auto& book = recents[n];
    if (availableRecent(book) && libraryui::acceptsFormat(book.path, SETTINGS.libraryFileTypes))
      reader->order.add(homeui::ShelfSource::Recent, uint16_t(n),
                        library::clixPathHash(book.path.c_str(), book.path.size()));
  }
  if (catalogReady) {
    for (int row = 0; row < shelfCatalog.count() && reader->order.count < shelfLimit; ++row)
      reader->order.add(homeui::ShelfSource::Index, uint16_t(row), shelfCatalog.hash(row));
  } else if (opened) {
    for (uint16_t row = 0; row < reader->index.bookCount() && reader->order.count < shelfLimit; ++row) {
      const auto ordinal = reader->index.ordinalForRow(library::SortOrder::DateAddedDesc, row);
      uint64_t hash = 0;
      if (!reader->index.readRecord(ordinal, reader->record) || !reader->index.readPathHash(reader->record, hash))
        break;
      std::string name;
      if (!reader->index.readName(reader->record, name) || !libraryui::acceptsFormat(name, SETTINGS.libraryFileTypes))
        continue;
      reader->order.add(homeui::ShelfSource::Index, ordinal, hash);
    }
  }
  const int count = reader->order.count;
  shelfPages = std::clamp((count + pageSize - 1) / pageSize, 1, requestedPages);
  shelfPage = std::clamp(shelfPage, 0, shelfPages - 1);
  if (recentBooks.size() > 1) recentBooks.resize(1);
  recentBooks.reserve(CoverGridHomeUi::MAX_BOOKS);
  for (int row = shelfPage * pageSize; row < std::min(count, (shelfPage + 1) * pageSize); ++row) {
    const auto& choice = reader->order.entries[row];
    RecentBook book;
    switch (choice.source) {
      case homeui::ShelfSource::Recent:
        book = recents[choice.index];
        break;
      case homeui::ShelfSource::Index:
        if (catalogReady && shelfCatalog.read(choice.index, book.path, book.title, book.author)) break;
        if (!opened) opened = reader->index.open(library::libraryIndexPath());
        if (!opened ||
            !reader->index.readRecord(catalogReady ? shelfCatalog.ordinal(choice.index) : choice.index,
                                      reader->record) ||
            !reader->index.readPath(reader->record, book.path))
          continue;
        if (!reader->index.readTitle(reader->record, book.title)) reader->index.readName(reader->record, book.title);
        reader->index.readAuthor(reader->record, book.author);
        if (reader->index.ioFailed()) continue;
        if (catalogReady) shelfCatalog.store(choice.index, book.path, book.title, book.author);
        break;
    }
    if (recentBooks.empty()) recentBooks.push_back(book);
    recentBooks.push_back(std::move(book));
  }
  LOG_DBG("HOME", "shelf catalog %s, preparation=%lu ms", catalogHit ? "hit" : "miss", millis() - started);
}

void HomeActivity::fillCoverGridFromLibrary() {
  if (recentBooks.size() >= CoverGridHomeUi::MAX_BOOKS) return;
  // Keep the index and record together off the task stack; reuse for every row.
  struct LibraryReader {
    library::LibraryIndexFile index;
    library::ClixRecord record;
  };
  auto reader = makeUniqueNoThrow<LibraryReader>();
  if (!reader) {
    LOG_ERR("HOME", "OOM: library index");
    return;
  }
  auto& index = reader->index;
  auto& record = reader->record;
  if (!index.open(library::libraryIndexPath())) {
    index.close();
    GUI.drawLoadingScreen(renderer, tr(STR_LIBRARY_REBUILDING));
    library::BuildStats stats;
    if (!library::buildLibraryIndex("/", stats, SETTINGS.libraryUseMetadata != 0) ||
        !index.open(library::libraryIndexPath())) {
      LOG_ERR("HOME", "Cannot populate cover grid from library");
      return;
    }
  }
  for (uint16_t row = 0; row < index.bookCount() && recentBooks.size() < CoverGridHomeUi::MAX_BOOKS; ++row) {
    RecentBook book;
    if (!index.readRecord(index.ordinalForRow(library::SortOrder::RecentDesc, row), record) ||
        !index.readPath(record, book.path))
      continue;
    if (!libraryui::acceptsFormat(book.path, SETTINGS.libraryFileTypes)) continue;
    if (std::any_of(recentBooks.begin(), recentBooks.end(),
                    [&](const RecentBook& existing) { return existing.path == book.path; }) ||
        RecentBooksStore::isMissing(book))
      continue;
    if (!index.readTitle(record, book.title) && !index.readName(record, book.title)) continue;
    index.readAuthor(record, book.author);
    if (index.ioFailed()) break;
    recentBooks.push_back(std::move(book));
  }
}

void HomeActivity::resolveGridCoverPaths() {
  for (auto& book : recentBooks) {
    if (!book.coverBmpPath.empty() && !FsHelpers::hasXtcExtension(book.path)) continue;
    // Constructors only derive cache paths; no metadata parsing or image generation.
    // Keep these large objects off the task stack and release each before the next book.
    if (FsHelpers::hasReflowableBookExtension(book.path)) {
      auto epub = makeUniqueNoThrow<Epub>(book.path, "/.crosspoint");
      if (!epub) {
        LOG_ERR("HOME", "OOM: EPUB thumbnail path");
        continue;
      }
      book.coverBmpPath = epub->getThumbBmpPath();
    } else if (FsHelpers::hasXtcExtension(book.path)) {
      auto xtc = makeUniqueNoThrow<Xtc>(book.path, "/.crosspoint", SETTINGS.xtcCoverRotation != 0);
      if (!xtc) {
        LOG_ERR("HOME", "OOM: XTC thumbnail path");
        continue;
      }
      book.coverBmpPath = xtc->getThumbBmpPath();
    }
  }
}

void HomeActivity::loadGridCover(RecentBook& book, int height, bool& showingLoading, Rect& popupRect) {
  const bool sizedThumb = book.coverBmpPath.find("[HEIGHT]") != std::string::npos;
  // XTC paths must first be resolved against the current rotation preference.
  if (!FsHelpers::hasXtcExtension(book.path) && (sizedThumb || !FsHelpers::hasReflowableBookExtension(book.path)) &&
      !book.coverBmpPath.empty() && Storage.exists(UITheme::getCoverThumbPath(book.coverBmpPath, height).c_str()))
    return;
  // Only one parser lives at a time; EPUB/XTC objects exceed the stack budget.
  if (FsHelpers::hasReflowableBookExtension(book.path)) {
    auto epub = makeUniqueNoThrow<Epub>(book.path, "/.crosspoint");
    if (!epub) {
      LOG_ERR("HOME", "OOM: cover EPUB");
      return;
    }
    book.coverBmpPath = epub->getThumbBmpPath();
    if (Storage.exists(epub->getThumbBmpPath(height).c_str())) return;
    if (!showingLoading) {
      showingLoading = true;
      if (!coverGridUi) dashboard.finishCover();
      if (SETTINGS.homeCoverNotice(SETTINGS.homeLayout)) {
        popupRect = GUI.drawLoadingScreen(renderer, tr(STR_LOADING_POPUP));
        GUI.fillPopupProgress(renderer, popupRect, 0);
      }
    }
    if (epub->generateThumbBmpFromSource(height)) {
      return;
    }
  } else if (FsHelpers::hasXtcExtension(book.path)) {
    auto xtc = makeUniqueNoThrow<Xtc>(book.path, "/.crosspoint", SETTINGS.xtcCoverRotation != 0);
    if (!xtc) {
      LOG_ERR("HOME", "OOM: cover XTC");
      return;
    }
    book.coverBmpPath = xtc->getThumbBmpPath();
    if (Storage.exists(xtc->getThumbBmpPath(height).c_str())) return;
    if (!showingLoading) {
      showingLoading = true;
      if (!coverGridUi) dashboard.finishCover();
      if (SETTINGS.homeCoverNotice(SETTINGS.homeLayout)) {
        popupRect = GUI.drawLoadingScreen(renderer, tr(STR_LOADING_POPUP));
        GUI.fillPopupProgress(renderer, popupRect, 0);
      }
    }
    if (xtc->load() && xtc->generateThumbBmp(height)) {
      return;
    }
  }
  book.coverBmpPath.clear();
}

bool HomeActivity::loadRecentCovers(int coverHeight) {
  bool pathsChanged = false;
  recentsLoading = true;
  bool showingLoading = false;
  Rect popupRect;

  int progress = 0;
  for (RecentBook& book : recentBooks) {
    // The cover grid shares one slot size; generating at any other height
    // would rescale the dithered thumb at draw time and alias badly.
    const int thumbHeight = coverGridUi ? coverGridUi->thumbHeightFor() : coverHeight;
    const bool hadPath = !book.coverBmpPath.empty();
    loadGridCover(book, thumbHeight, showingLoading, popupRect);
    if (!FsHelpers::hasEpubExtension(book.path) && !FsHelpers::hasXtcExtension(book.path))
      pathsChanged |= !hadPath && !book.coverBmpPath.empty();
    ++progress;
    if (showingLoading && SETTINGS.homeCoverNotice(SETTINGS.homeLayout))
      GUI.fillPopupProgress(renderer, popupRect, progress * 100 / recentBooks.size());
  }
  const bool changed = showingLoading || pathsChanged;
  if (changed) coverBufferStored = false;
  recentsLoaded = true;
  recentsLoading = false;
  return changed;
}

void HomeActivity::onEnter() {
  Activity::onEnter();
  libraryWarmInputAt = millis();
  libraryWarmMediaRevision = Storage.mediaRevision();
  libraryWarmRevision = library::libraryContentRevision();
  libraryWarmArtRevision = homecover::sceneRevision();
  libraryWarmOrientation = static_cast<uint8_t>(renderer.getOrientation());
  configureLibraryWarmup();
  setEdgeBackEnabled(false);
  homemenu::Store::instance().load();

  hasOpdsServers = false;
  hasPlugins = false;

  coverGridUi.reset();
  dashboard.begin();
  shelf::autostartFromEnv(renderer, mappedInput);
  initializeContent();
  entryPhase = EntryPhase::Ready;
  requestUpdate();
}

void HomeActivity::initializeContent() {
  loadRecentBooks(1);
  hasContinueReading = !recentBooks.empty();
  selectorIndex = hellosticky::bento::kItemHero;

  if (shelf::takeHomeReturn()) {
    if (const int shelfRow = shelf::lastFolderOnHome(); shelfRow >= 0) {
      selectorIndex = (shelfRow == 0) ? hellosticky::bento::kItemGames : hellosticky::bento::kItemRead;
    }
  }
  requestUpdate();
}

// FORK: rebuilds Home's books in place after the book menu changes one (read
// state, removal, deletion) without moving the cursor.
void HomeActivity::reloadHomeBooks() {
  freeCoverBuffer();
  recentsLoaded = false;
  dashboardDirty = true;
  homecover::invalidateScenes();
  const int previous = selectorIndex;
  initializeContent();
  const int total = hellosticky::bento::kItemCount;
  selectorIndex = total > 0 ? std::min(previous, total - 1) : 0;
}

void HomeActivity::onExit() {
  libraryWarmInterrupted = true;
  libraryWarmFile.close();
  libraryWarmup.release();
  Activity::onExit();

  coverGridUi.reset();

  // Free the stored cover buffer if any
  freeCoverBuffer();
}

bool HomeActivity::storeCoverBuffer() {
  // render() must have already set the cover rect; without it we'd be back to
  // cloning the whole framebuffer.
  if (coverRectW <= 0 || coverRectH <= 0) return false;
  freeCoverBuffer();
  const size_t needed = renderer.getRegionByteSize(coverRectX, coverRectY, coverRectW, coverRectH);
  if (needed == 0) return false;
  coverBuffer = makeUniqueNoThrow<uint8_t[]>(needed);
  if (!coverBuffer) {
    LOG_ERR("HOME", "OOM: cover buffer (%u bytes)", (unsigned)needed);
    return false;
  }
  coverBufferSize = needed;
  if (!renderer.copyRegionToBuffer(coverRectX, coverRectY, coverRectW, coverRectH, coverBuffer.get(),
                                   coverBufferSize)) {
    coverBuffer.reset();
    coverBufferSize = 0;
    return false;
  }
  return true;
}

bool HomeActivity::restoreCoverBuffer() {
  if (!coverBuffer || coverRectW <= 0 || coverRectH <= 0) return false;
  return renderer.copyBufferToRegion(coverRectX, coverRectY, coverRectW, coverRectH, coverBuffer.get(),
                                     coverBufferSize);
}

void HomeActivity::freeCoverBuffer() {
  if (coverBuffer) {
    coverBuffer.reset();
  }
  coverBufferSize = 0;
  coverBufferStored = false;
}

void HomeActivity::loop() {
  if (entryPhase != EntryPhase::Ready) {
    entryPhase = EntryPhase::Ready;
    requestUpdate();
    return;
  }

  if (WhatsNewActivity::takeBootPending()) {
    if (auto whatsNew = makeUniqueNoThrow<WhatsNewActivity>(renderer, mappedInput)) {
      startActivityForResult(std::move(whatsNew), [this](const ActivityResult&) { requestUpdate(); });
      return;
    }
  }
  if (optionPopup.isActive()) {
    optionPopup.handleInput(mappedInput, [this] { requestUpdate(); });
    return;
  }

  auto activateBentoItem = [this](int item) {
    switch (item) {
      case hellosticky::bento::kItemHero:
        if (!recentBooks.empty() && hellosticky::sd::isBookPath(recentBooks[0].path)) {
          onSelectBook(recentBooks[0].path);
        } else {
          onLibraryOpen();
        }
        break;
      case hellosticky::bento::kItemRead:
        onLibraryOpen();
        break;
      case hellosticky::bento::kItemStudy:
        shelf::openUtility("FLASHCARDS", renderer, mappedInput);
        break;
      case hellosticky::bento::kItemTutor:
        shelf::openUtility("GRADE 6 TUTOR", renderer, mappedInput);
        break;
      case hellosticky::bento::kItemVoice:
        shelf::openUtility("VOICE STUDIO", renderer, mappedInput);
        break;
      case hellosticky::bento::kItemPet:
        shelf::openUtility("PET", renderer, mappedInput);
        break;
      case hellosticky::bento::kItemParentSetup:
        activityManager.goToSettings();
        break;
      case hellosticky::bento::kItemGames:
        shelf::openFolder(0, renderer, mappedInput);
        break;
      default:
        break;
    }
  };

  // Touchscreen tap support on Hero Card & 6 Bento Tiles
  int tapX = 0, tapY = 0;
  if (mappedInput.wasScreenTapped(tapX, tapY)) {
    const auto layout = hellosticky::bento::computeLayout(renderer.getScreenWidth(), renderer.getScreenHeight());
    if (layout.questPill.contains(tapX, tapY)) {
      activityManager.pushActivity(std::make_unique<hellosticky::QuestStatusActivity>(renderer, mappedInput));
      return;
    }
    const int hit = hellosticky::bento::hitTest(layout, tapX, tapY);
    if (hit >= 0) {
      selectorIndex = hit;
      activateBentoItem(hit);
      return;
    }
  }

  // Long press Confirm on Hero Card opens Book Options when a book is open
  if (mappedInput.wasLongPressed(MappedInputManager::Button::Confirm, 1000)) {
    if (selectorIndex == hellosticky::bento::kItemHero && !recentBooks.empty()) {
      showBookOptions(recentBooks[0]);
      return;
    }
  }

  // Physical button navigation
  int moveDir = 0;
  buttonNavigator.onNextPress([&moveDir] { moveDir = 1; });
  buttonNavigator.onPreviousPress([&moveDir] { moveDir = -1; });
  if (mappedInput.wasReleased(MappedInputManager::Button::Right)) moveDir = 1;
  if (mappedInput.wasReleased(MappedInputManager::Button::Left)) moveDir = -1;

  if (moveDir != 0) {
    selectorIndex = (selectorIndex + moveDir + hellosticky::bento::kItemCount) % hellosticky::bento::kItemCount;
    requestUpdate();
    return;
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    activateBentoItem(selectorIndex);
    return;
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    if (hasContinueReading && !recentBooks.empty()) {
      onSelectBook(recentBooks[0].path);
      return;
    }
  }

  if (dashboard.pollDate()) {
    requestUpdate();
  }
}

bool HomeActivity::prepareGridCover(RecentBook& book, int height) {
  if (FsHelpers::hasReflowableBookExtension(book.path)) {
    auto epub = makeUniqueNoThrow<Epub>(book.path, "/.crosspoint");
    if (!epub) {
      LOG_ERR("HOME", "OOM: cover preparation");
      return false;
    }
    book.coverBmpPath = epub->getThumbBmpPath();
    if (Storage.exists(epub->getThumbBmpPath(height).c_str())) return true;
    if (epub->generateThumbBmpFromSource(height)) return true;
  } else if (FsHelpers::hasXtcExtension(book.path)) {
    auto xtc = makeUniqueNoThrow<Xtc>(book.path, "/.crosspoint", SETTINGS.xtcCoverRotation != 0);
    if (!xtc) {
      LOG_ERR("HOME", "OOM: XTC cover preparation");
      return false;
    }
    book.coverBmpPath = xtc->getThumbBmpPath();
    if (Storage.exists(xtc->getThumbBmpPath(height).c_str())) return true;
    if (xtc->load() && xtc->generateThumbBmp(height)) return true;
  } else
    return false;
  book.coverBmpPath.clear();
  return false;
}

void HomeActivity::configureLibraryWarmup() {
  auto target = toybox::makeTarget(renderer);
  const auto grid = libraryui::preparationGrid(target.deviceContext(), false);
  libraryWarmArea =
      grid.card(0).inset(freeink::ui::Insets{pixelui::kBorder, pixelui::kBorder, pixelui::kBorder, pixelui::kBorder});
  libraryWarmFallbackHeight =
      libraryui::preparationCoverHeight(target.deviceContext(), false, libraryui::kFooterHeight);
}

bool HomeActivity::continueLibraryWarmup(void* context) {
  auto& self = *static_cast<HomeActivity*>(context);
  return !self.libraryWarmInterrupted && activityManager.idleWorkIsCurrent(self) &&
         self.libraryWarmRevision == library::libraryContentRevision() &&
         self.libraryWarmArtRevision == homecover::sceneRevision() &&
         self.libraryWarmMediaRevision == Storage.mediaRevision();
}

void HomeActivity::runIdleWork() {
  if (entryPhase == EntryPhase::Preparing) {
    initializeContent();
    entryPhase = EntryPhase::Painting;
    requestUpdate();
    return;
  }
  if (!continueLibraryWarmup(this)) {
    libraryWarmup.cancel();
    return;
  }
  if (coverGridUi && recentsLoading) {
    if (gridPreparationIndex < recentBooks.size())
      prepareGridCover(recentBooks[gridPreparationIndex++], coverGridUi->thumbHeightFor());
    if (gridPreparationIndex >= recentBooks.size()) {
      recentsLoading = false;
      recentsLoaded = true;
      coverGridUi->refreshCoverPaths();
      requestUpdate();
    }
    return;
  }
  if (nativeShelfPending()) {
    if (!libraryWarmup.enabled()) {
      shelfNativeIndex = recentBooks.size();
      return;
    }
    if (libraryWarmup.writing()) {
      libraryWarmup.step();
      if (!libraryWarmup.writing()) ++shelfNativeIndex;
      return;
    }
    const auto area = coverGridUi->coverArea(shelfNativeIndex);
    const auto& book = recentBooks[shelfNativeIndex];
    const auto thumb = UITheme::getCoverThumbPath(book.coverBmpPath, coverGridUi->thumbHeightFor());
    if (area.width > 0 && area.height > 0 && Storage.openFileForRead("HOME", thumb, libraryWarmFile)) {
      libraryui::PreparedCoverCache::Info info;
      const auto key = libraryui::PreparedCoverCache::key(renderer, area);
      const auto bytes = renderer.getPackedRegionByteSize(area.x, area.y, area.width, area.height);
      if (!libraryui::PreparedCoverCache::inspect(libraryWarmFile, key, bytes, info))
        libraryWarmup.prepare(renderer, libraryWarmBitmap, area, key, thumb.c_str(),
                              &HomeActivity::continueLibraryWarmup, this);
      libraryWarmFile.close();
    }
    if (!libraryWarmup.writing()) ++shelfNativeIndex;
    return;
  }
  const auto advance = [this] {
    if (++libraryWarmIndex >= 9) libraryWarmup.release();
  };
  if (libraryWarmup.writing()) {
    libraryWarmup.step();
    if (!libraryWarmup.writing()) advance();
    return;
  }
  const auto& books = RECENT_BOOKS.getBooks();
  if (libraryWarmIndex >=
      std::min<size_t>(libraryui::gridCapacity(renderer.getScreenWidth(), renderer.getScreenHeight()), books.size())) {
    libraryWarmIndex = 9;
    libraryWarmup.release();
    return;
  }
  const auto& path = books[libraryWarmIndex.load()].path;
  if (!FsHelpers::hasEpubExtension(path) && !FsHelpers::hasXtcExtension(path)) {
    advance();
    return;
  }
  const auto area = libraryWarmArea;
  const int heights[] = {area.height, libraryWarmFallbackHeight};
  for (const int height : heights) {
    std::snprintf(libraryWarmPath, sizeof(libraryWarmPath), "/.crosspoint/%s_%lu/thumb_%s%d.bmp",
                  FsHelpers::hasXtcExtension(path) ? "xtc" : "epub",
                  static_cast<unsigned long>(std::hash<std::string>{}(path)),
                  FsHelpers::hasXtcExtension(path) && SETTINGS.xtcCoverRotation ? "ccw3_" : "", height);
    if (!Storage.openFileForRead("HOME", libraryWarmPath, libraryWarmFile)) continue;
    libraryui::PreparedCoverCache::Info info;
    const auto key = libraryui::PreparedCoverCache::key(renderer, area);
    const auto bytes = renderer.getPackedRegionByteSize(area.x, area.y, area.width, area.height);
    if (!libraryui::PreparedCoverCache::inspect(libraryWarmFile, key, bytes, info))
      libraryWarmup.prepare(renderer, libraryWarmBitmap, area, key, libraryWarmPath,
                            &HomeActivity::continueLibraryWarmup, this);
    libraryWarmFile.close();
    break;
  }
  if (!libraryWarmup.writing()) advance();
}

void HomeActivity::render(RenderLock&&) {
  if (entryPhase == EntryPhase::Blocking) return;
  if (optionPopup.isActive()) {
    optionPopup.render(renderer);
    renderer.displayBuffer();
    return;
  }

  renderer.clearScreen();
  const bool hasBook = !recentBooks.empty();
  const std::string title = hasBook ? recentBooks[0].title : "";
  const std::string author = hasBook ? recentBooks[0].author : "";
  hellosticky::bento::renderHome(renderer, selectorIndex, title, author, hasBook);

  renderer.displayBuffer(cleanInitialRefresh && !firstRenderDone ? HalDisplay::HALF_REFRESH
                                                                 : HalDisplay::FAST_REFRESH);
  firstRenderDone = true;
  dashboardDirty = false;
  lastHomePaint = paintclock::counter();
  entryPhase = EntryPhase::Ready;
}

void HomeActivity::onSelectBook(const std::string& path) { activityManager.goToReader(path); }

void HomeActivity::onFileBrowserOpen() { activityManager.goToFileBrowser(); }

void HomeActivity::onLibraryOpen() { activityManager.goToLibrary(); }

void HomeActivity::onSettingsOpen() { activityManager.goToSettings(); }

void HomeActivity::onFileTransferOpen() { activityManager.goToFileTransfer(); }

void HomeActivity::onOpdsBrowserOpen() { activityManager.goToBrowser(); }

void HomeActivity::onPluginsOpen() { activityManager.goToPlugins(hasOpdsServers); }

void HomeActivity::showBookOptions(const RecentBook& book) {
  const bool read = isBookRead(book.path);
  const char* OPTIONS[] = {
      tr(STR_OPEN),
      read ? tr(STR_MARK_AS_UNREAD) : tr(STR_MARK_AS_READ),
      tr(STR_DELETE)
  };
  optionPopup.show(tr(STR_BOOK), book.title.c_str(), OPTIONS, 3, 0,
                   [this, book, read](const int choice) {
                     if (choice == 0) {
                       onSelectBook(book.path);
                     } else if (choice == 1) {
                       setBookReadStatus(book.path, book.title, book.author, !read);
                       reloadHomeBooks();
                       requestUpdate();
                     } else if (choice == 2) {
                       promptDeleteBook(book.path, book.title);
                     }
                   });
  requestUpdate();
}

void HomeActivity::promptDeleteBook(const std::string& path, const std::string& title) {
  if (path.empty()) return;
  auto confirmation =
      makeUniqueNoThrow<ConfirmationActivity>(renderer, mappedInput, tr(STR_DELETE) + std::string("? "), title);
  if (!confirmation) {
    LOG_ERR("HOME", "OOM: delete confirmation");
    return;
  }
  startActivityForResult(std::move(confirmation), [this, path](const ActivityResult& result) {
    if (!result.isCancelled) {
      LOG_DBG("HOME", "Deleting %s", path.c_str());
      removeBookFile(path);
      RECENT_BOOKS.removeByPath(path);
      RECENT_BOOKS.saveToFile();
      if (APP_STATE.openEpubPath == path) {
        APP_STATE.openEpubPath.clear();
        APP_STATE.saveToFile();
      }
      GUI.drawPopup(renderer, tr(STR_LIBRARY_REBUILDING));
      library::BuildStats stats;
      library::buildLibraryIndex("/", stats, SETTINGS.libraryUseMetadata != 0);
      library_sync::syncIndexToRecents(10);

      reloadHomeBooks();
    }
    requestUpdate();
  });
}
