#pragma once

#include <Epub/Page.h>
#include <I18n.h>

#include <cstdio>
#include <memory>
#include <string>

#include "activities/Activity.h"
#include "apps_local/words/VocabularyStorage.h"
#include "components/OptionPopup.h"
#include "util/Dictionary.h"

// Controller for dictionary lookup: renders the background page, runs the
// lookup against the active StarDict dictionary, and either opens
// DictionaryDefinitionActivity or displays a status popup (Looking up,
// Indexing, Not found, Error).
class DictionaryWordSelectActivity final : public Activity {
 public:
  explicit DictionaryWordSelectActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                        std::unique_ptr<Page> page, int marginLeft, int marginTop,
                                        std::string lookupText = {}, std::unique_ptr<vocabulary::Context> source = {},
                                        std::string sourceLanguage = {}, bool captureRequested = false,
                                        bool translate = false, const char* dictionary = nullptr,
                                        std::string readerTitle = {},
                                        std::vector<ReaderLookupHighlight> highlights = {})
      : Activity("DictionaryWordSelect", renderer, mappedInput),
        page(std::move(page)),
        marginLeft(marginLeft),
        marginTop(marginTop),
        lookupText(std::move(lookupText)),
        source(std::move(source)),
        sourceLanguage(std::move(sourceLanguage)),
        captureRequested(captureRequested),
        translate(translate),
        dictionaryOverride(dictionary != nullptr),
        readerTitle(std::move(readerTitle)),
        readerHighlights(std::move(highlights)) {
    if (dictionary) std::snprintf(dictionaryName, sizeof(dictionaryName), "%s", dictionary);
  }

  bool drawsOwnStationeryFrame() const override { return !readerTitle.empty(); }
  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  enum class Popup : uint8_t { None, Busy, NotFound, Error };

  void performLookup();
  void showLookupResult();

  std::unique_ptr<Page> page;
  const int marginLeft;
  const int marginTop;
  int fontId = 0;

  std::string lookupText;
  std::unique_ptr<vocabulary::Context> source;
  std::string sourceLanguage;
  const bool captureRequested;
  const bool translate;
  const bool dictionaryOverride;
  char dictionaryName[32]{};
  std::string readerTitle;
  std::vector<ReaderLookupHighlight> readerHighlights;
  bool lookupPending = false;
  Dictionary dict;
  bool dictOpenAttempted = false;
  bool dictOpenOk = false;
  bool dictNeedsIndex = false;

  OptionPopup lookupResult;
  Popup popup = Popup::None;
  StrId popupMsg = StrId::STR_DICT_NOT_FOUND;
  unsigned long popupTime = 0;
};
