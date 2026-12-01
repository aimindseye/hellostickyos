// Ported from Sticky Bunny — Book of Answers (https://github.com/limengdu/reTerminal_Sticky_Bunny)
// Copyright (c) 2026 limengdu — MIT License
#pragma once

#include <memory>

#include "../../activities/Activity.h"
#include "book_of_answers_state.h"

class BookOfAnswersActivity final : public Activity {
 public:
  BookOfAnswersActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);
  ~BookOfAnswersActivity() override;

  static std::unique_ptr<Activity> create(GfxRenderer& renderer, MappedInputManager& mappedInput);

  bool allowsEdgeBack() const override { return true; }
  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  void reveal();
  bool wrapLines(const char* text, int fontId, int maxW, char lines[][64], int maxLines, int& outCount) const;

  BookOfAnswersState state_;
  size_t msgIdx_ = kBookOfAnswersNoIndex;
  size_t cryIdx_ = kBookOfAnswersNoIndex;
  uint32_t animDeadlineMs_ = 0;
  bool fullRefresh_ = true;
  GfxRenderer::Orientation savedOrientation_ = GfxRenderer::Portrait;
};
