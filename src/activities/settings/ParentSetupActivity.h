#pragma once

#include <array>

#include "activities/Activity.h"
#include "components/OptionPopup.h"
#include "hellosticky/parent_pin.h"

class ParentSetupActivity final : public Activity {
 public:
  ParentSetupActivity(GfxRenderer& renderer, MappedInputManager& input, bool confirmOnly = false)
      : Activity("ParentSetup", renderer, input), confirmOnly(confirmOnly) {}
  bool drawsOwnStationeryFrame() const override { return true; }
  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  enum class View { Unlock, Create, Confirm, Unavailable, Setup, Reading, Goals, QuietHours, Maintenance };
  View view = View::Unavailable;
  std::array<char, hellosticky::parentpin::length> digits{}, candidate{};
  int digitCount = 0;
  int selected = 0;
  const bool confirmOnly;
  bool changingPin = false;
  bool buttonFocus = false;
  OptionPopup optionPopup;
  std::string status;

  void show(View screen);
  void submitPin();
  void authorize();
  void pressKey(int key);
  bool keypad() const;
  bool showsBack() const;
  void pickDictionary();
  void saveDictionary(const char* option);
  void activateRow(int index);
  void pickGoalRule();
  void editGoal(int index);
  void editQuietTime(bool end);
  int rowCount() const;
};
