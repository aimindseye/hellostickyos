#pragma once

#include <BoardConfig.h>

#include "../../activities/Activity.h"
#include "CrossInkStatsImport.h"
#include "ReadingStatsScreens.h"
#if !FREEINK_DEVICE_STICKY
#include "ReadingProgressSync.h"
#include "ReadingStatsCloudClient.h"
#include "ReadingStatsUpload.h"
#endif

class ReadingStatsSyncActivity final : public Activity {
 public:
  ReadingStatsSyncActivity(GfxRenderer& renderer, MappedInputManager& input, bool fromCrossInk = false)
      : Activity("ReadingStatsImport", renderer, input),
#if !FREEINK_DEVICE_STICKY
        client(&cancelRequest, this),
#endif
        fromCrossInk(fromCrossInk) {}
  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool preventAutoSleep() override { return result == readingstats::cloud::Result::Busy; }

 private:
#if !FREEINK_DEVICE_STICKY
  readingstats::cloud::Client client;
#endif
  bool fromCrossInk = false;
  std::unique_ptr<readingstats::crossink::Importer> crossink;
  char importCounts[128]{};
#if !FREEINK_DEVICE_STICKY
  std::unique_ptr<readingstats::cloud::Importer> importer;
  std::unique_ptr<readingstats::cloud::Uploader> uploader;
  std::unique_ptr<readingstats::cloud::ProgressSync> progress;
  enum class Phase { UploadStats, DownloadStats, Progress };
  Phase phase = Phase::UploadStats;
  bool ownsWifi = false, waitingWifi = false;
  static bool cancelRequest(void* context);
  void beginDownload();
#endif
  readingstats::cloud::Result result = readingstats::cloud::Result::Idle;
  readingui::Work work;
  toybox::Interactions interactions;
  uint32_t books = 0;
  uint32_t lastProgressMs = 0;
  bool cancelFlag = false, ready = false;
  void start();
  void done();
  void action(freeink::ui::ActionId action);
  const char* message() const;
};
