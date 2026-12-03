#pragma once

#include <GfxRenderer.h>
#include <HalDisplay.h>
#include <HalStorage.h>
#include <Memory.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "MappedInputManager.h"
#include "activities/Activity.h"
#include "apps_local/Shelf.h"
#include "fontIds.h"
#include "hellosticky/hk_game_ui.h"
#include "hellosticky/sd_paths.h"
#include "hellosticky/study_gate.h"

namespace hellosticky {

// ============================================================================
// 1. "24" MATH CARD GAME
// ============================================================================
class Math24Activity final : public Activity {
 public:
  Math24Activity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("24 MATH", renderer, mappedInput) {}

  static std::unique_ptr<Activity> create(GfxRenderer& r, MappedInputManager& in) {
    return makeUniqueNoThrow<Math24Activity>(r, in);
  }

  void onEnter() override {
    Activity::onEnter();
    puzzleIdx = static_cast<int>(millis() % kPuzzleCount);
    streak = 0;
    loadPuzzle(puzzleIdx);
    requestUpdate();
  }

  bool drawsOwnStationeryFrame() const override { return BoardConfig::isSticky(); }

  void loop() override {
    if (!surfaceRevealed()) return;
    if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
      shelf::leave(renderer, mappedInput);
      return;
    }

    int tx = 0, ty = 0;
    if (mappedInput.wasScreenTapped(tx, ty)) {
      if (gameui::handleHeaderTap(renderer, tx, ty)) return;
      if (BoardConfig::isSticky() && stationery::compactBackBox().contains(tx, ty)) {
        shelf::leave(renderer, mappedInput);
        return;
      }
      handleTap(tx, ty);
      return;
    }

    // Focus order: 0..3 cards, 4..7 ops (+,-,*,/), 8..10 actions (Undo, Reset, Next)
    if (mappedInput.wasReleased(MappedInputManager::Button::Right) ||
        mappedInput.wasReleased(MappedInputManager::Button::Down)) {
      focusIdx = (focusIdx + 1) % 11;
      requestUpdate();
      return;
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::Left) ||
        mappedInput.wasReleased(MappedInputManager::Button::Up)) {
      focusIdx = (focusIdx + 10) % 11;
      requestUpdate();
      return;
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      activateIndex(focusIdx);
      return;
    }
  }

  void render(RenderLock&&) override {
    const int w = renderer.getScreenWidth();
    const int h = renderer.getScreenHeight();
    renderer.clearScreen();

    char badge[32];
    std::snprintf(badge, sizeof(badge), "Streak:%d  *%u", streak,
                  static_cast<unsigned>(StudyGate::instance().starCoins()));
    gameui::drawHeader(renderer, "24 Math", badge);

    gameui::drawCentered(renderer, UI_10_FONT_ID, gameui::contentTop(renderer), statusMsg.c_str(),
                         EpdFontFamily::BOLD);

    // 4 Card boxes (2x2 grid)
    for (int i = 0; i < 4; ++i) {
      const bento::Box b = cardBox(w, h, i);
      if (!active[i]) {
        bento::drawRoundRect(renderer, b.x, b.y, b.w, b.h, 12, 1, true);
        continue;
      }
      const bool picked = (selectedCard == i);
      const bool focused = (focusIdx == i);
      bento::drawRoundRect(renderer, b.x, b.y, b.w, b.h, 12, (picked || focused) ? 4 : 2, true);
      if (picked) {
        bento::drawMiniBow(renderer, b.x + b.w - 18, b.y);
      }
      char numBuf[16];
      formatVal(vals[i], numBuf, sizeof(numBuf));
      const int tw = renderer.getTextWidth(UI_12_FONT_ID, numBuf, EpdFontFamily::BOLD);
      const int lh = renderer.getLineHeight(UI_12_FONT_ID);
      renderer.drawText(UI_12_FONT_ID, b.x + (b.w - tw) / 2, b.y + (b.h - lh) / 2, numBuf, true, EpdFontFamily::BOLD);
    }

    // 4 Operator buttons: + - x /
    static constexpr const char* kOps[4] = {"+", "-", "x", "/"};
    for (int i = 0; i < 4; ++i) {
      const bento::Box b = opBox(w, h, i);
      const bool sel = (selectedOp == i);
      const bool foc = (focusIdx == 4 + i);
      gameui::drawButton(renderer, b, kOps[i], foc, sel);
    }

    // 3 Action buttons: Undo, Reset, Next
    static constexpr const char* kActs[3] = {"Undo", "Reset", "Next"};
    for (int i = 0; i < 3; ++i) {
      const bento::Box b = actBox(w, h, i);
      gameui::drawButton(renderer, b, kActs[i], focusIdx == 8 + i, false);
    }

    gameui::drawFooter(renderer, "Card, operator, card");
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
  }

 private:
  static constexpr int kPuzzleCount = 16;
  static constexpr int kPuzzles[kPuzzleCount][4] = {
      {1, 2, 3, 4}, {2, 3, 4, 6}, {3, 3, 8, 8}, {1, 5, 5, 5}, {4, 6, 8, 2}, {2, 2, 6, 8}, {4, 4, 7, 7}, {1, 4, 5, 6},
      {3, 4, 5, 6}, {6, 6, 6, 6}, {3, 6, 6, 8}, {2, 4, 6, 8}, {1, 3, 4, 6}, {2, 5, 7, 8}, {1, 2, 6, 8}, {3, 5, 7, 9},
  };

  struct Snapshot {
    float vals[4];
    bool active[4];
  };

  int puzzleIdx = 0;
  int streak = 0;
  int focusIdx = 0;
  int selectedCard = -1;
  int selectedOp = -1;
  bool solved = false;
  float vals[4]{};
  bool active[4]{true, true, true, true};
  std::vector<Snapshot> history;
  std::string statusMsg = "Make 24 using all 4 cards!";

  static void formatVal(float v, char* out, size_t len) {
    const float rounded = std::round(v);
    if (std::fabs(v - rounded) < 0.001f) {
      std::snprintf(out, len, "%d", static_cast<int>(rounded));
    } else {
      std::snprintf(out, len, "%.1f", static_cast<double>(v));
    }
  }

  bento::Box cardBox(int w, int h, int idx) const {
    const int pad = 34;
    const int gap = 16;
    const int cw = (w - pad * 2 - gap) / 2;
    const int top = gameui::contentTop(renderer) + 42;
    const int ch = std::min(220, (opBox(w, h, 0).y - top - 2 * gap) / 2);
    return {pad + (idx % 2) * (cw + gap), top + (idx / 2) * (ch + gap), cw, ch};
  }

  static bento::Box opBox(int w, int h, int idx) {
    const int pad = 34;
    const int gap = 12;
    const int bw = (w - pad * 2 - gap * 3) / 4;
    const int top = h - 188;
    return {pad + idx * (bw + gap), top, bw, 52};
  }

  static bento::Box actBox(int w, int h, int idx) {
    const int pad = 34;
    const int gap = 12;
    const int bw = (w - pad * 2 - gap * 2) / 3;
    const int top = h - 120;
    return {pad + idx * (bw + gap), top, bw, 48};
  }

  void loadPuzzle(int idx) {
    puzzleIdx = (idx + kPuzzleCount) % kPuzzleCount;
    for (int i = 0; i < 4; ++i) {
      vals[i] = static_cast<float>(kPuzzles[puzzleIdx][i]);
      active[i] = true;
    }
    history.clear();
    selectedCard = -1;
    selectedOp = -1;
    solved = false;
    statusMsg = "Make 24 using all 4 cards!";
  }

  void handleTap(int x, int y) {
    const int w = renderer.getScreenWidth();
    const int h = renderer.getScreenHeight();
    for (int i = 0; i < 4; ++i) {
      if (cardBox(w, h, i).contains(x, y)) {
        focusIdx = i;
        activateIndex(i);
        return;
      }
    }
    for (int i = 0; i < 4; ++i) {
      if (opBox(w, h, i).contains(x, y)) {
        focusIdx = 4 + i;
        activateIndex(4 + i);
        return;
      }
    }
    for (int i = 0; i < 3; ++i) {
      if (actBox(w, h, i).contains(x, y)) {
        focusIdx = 8 + i;
        activateIndex(8 + i);
        return;
      }
    }
  }

  void activateIndex(int idx) {
    if (idx >= 0 && idx < 4) {
      if (!active[idx] || solved) return;
      if (selectedCard == -1 || selectedOp == -1) {
        selectedCard = (selectedCard == idx) ? -1 : idx;
        requestUpdate();
        return;
      }
      if (selectedCard == idx) {
        selectedCard = -1;
        requestUpdate();
        return;
      }
      // Combine selectedCard (op) idx
      const float a = vals[selectedCard];
      const float b = vals[idx];
      if (selectedOp == 3 && std::fabs(b) < 0.0001f) {
        statusMsg = "Cannot divide by zero!";
        requestUpdate();
        return;
      }
      Snapshot snap;
      std::memcpy(snap.vals, vals, sizeof(vals));
      std::memcpy(snap.active, active, sizeof(active));
      history.push_back(snap);

      float res = 0.0f;
      if (selectedOp == 0) res = a + b;
      else if (selectedOp == 1) res = a - b;
      else if (selectedOp == 2) res = a * b;
      else res = a / b;

      vals[idx] = res;
      active[selectedCard] = false;
      selectedCard = idx;
      selectedOp = -1;

      int rem = 0;
      for (int i = 0; i < 4; ++i) {
        if (active[i]) ++rem;
      }
      if (rem == 1) {
        if (std::fabs(res - 24.0f) < 0.001f) {
          solved = true;
          ++streak;
          StudyGate::instance().awardGameWinCoins();
          if (streak % 3 == 0) {
            StudyGate::instance().awardGameWinCoins();
            statusMsg = "24! 3-Streak Bonus Coins! Tap Next.";
          } else {
            statusMsg = "Exact 24! Coins Earned! Tap Next.";
          }
        } else {
          statusMsg = "Not 24! Try Undo or Reset.";
        }
      } else {
        statusMsg = "Nice move! Keep going to 24.";
      }
      requestUpdate();
    } else if (idx >= 4 && idx < 8) {
      if (solved || selectedCard == -1) return;
      selectedOp = idx - 4;
      requestUpdate();
    } else if (idx == 8) {
      // Undo
      if (!history.empty() && !solved) {
        const Snapshot& last = history.back();
        std::memcpy(vals, last.vals, sizeof(vals));
        std::memcpy(active, last.active, sizeof(active));
        history.pop_back();
        selectedCard = -1;
        selectedOp = -1;
        statusMsg = "Undid last move.";
        requestUpdate();
      }
    } else if (idx == 9) {
      // Once credited, this round ends at Next.
      if (solved) return;
      loadPuzzle(puzzleIdx);
      requestUpdate();
    } else if (idx == 10) {
      // Next
      if (!solved) streak = 0;
      loadPuzzle(puzzleIdx + 1);
      requestUpdate();
    }
  }
};

// ============================================================================
// 2. 4-QUADRANT COORDINATE BATTLESHIP (-5 to +5 Cartesian Plane)
// ============================================================================
class CoordBattleshipActivity final : public Activity {
 public:
  CoordBattleshipActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("COORD BATTLESHIP", renderer, mappedInput) {}

  static std::unique_ptr<Activity> create(GfxRenderer& r, MappedInputManager& in) {
    return makeUniqueNoThrow<CoordBattleshipActivity>(r, in);
  }

  void onEnter() override {
    Activity::onEnter();
    resetBoard();
    requestUpdate();
  }

  bool drawsOwnStationeryFrame() const override { return BoardConfig::isSticky(); }

  void loop() override {
    if (!surfaceRevealed()) return;
    if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
      shelf::leave(renderer, mappedInput);
      return;
    }

    int tx = 0, ty = 0;
    if (mappedInput.wasScreenTapped(tx, ty)) {
      if (gameui::handleHeaderTap(renderer, tx, ty)) return;
      if (BoardConfig::isSticky() && stationery::compactBackBox().contains(tx, ty)) {
        shelf::leave(renderer, mappedInput);
        return;
      }
      handleTap(tx, ty);
      return;
    }

    if (mappedInput.wasReleased(MappedInputManager::Button::Left)) {
      curX = std::max(-5, curX - 1);
      requestUpdate();
      return;
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::Right)) {
      curX = std::min(5, curX + 1);
      requestUpdate();
      return;
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::Up)) {
      curY = std::min(5, curY + 1);
      requestUpdate();
      return;
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::Down)) {
      curY = std::max(-5, curY - 1);
      requestUpdate();
      return;
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      if (won) {
        resetBoard();
      } else {
        fireAt(curX, curY);
      }
      requestUpdate();
      return;
    }
  }

  void render(RenderLock&&) override {
    const int w = renderer.getScreenWidth();
    const int h = renderer.getScreenHeight();
    renderer.clearScreen();

    char badge[32];
    std::snprintf(badge, sizeof(badge), "Hits:%d/%d  Shots:%d", hits, totalShipCells, shots);
    gameui::drawHeader(renderer, "Coord Battleship", badge);

    // Coordinate & Quadrant readout
    char coordBuf[64];
    std::snprintf(coordBuf, sizeof(coordBuf), "Target: (%d, %d)   %s", curX, curY, quadrantName(curX, curY));
    const int top = gameui::contentTop(renderer);
    gameui::drawCentered(renderer, UI_12_FONT_ID, top, coordBuf, EpdFontFamily::BOLD);
    gameui::drawCentered(renderer, UI_10_FONT_ID, top + 44, statusMsg.c_str());

    // 11x11 Cartesian grid (-5..+5)
    const auto grid = gridBox(w, h);
    const int cell = grid.w / 11;
    const int gridW = grid.w;
    const int gx0 = grid.x;
    const int gy0 = grid.y;

    // Grid lines
    for (int i = 0; i <= 11; ++i) {
      bento::vline(renderer, gx0 + i * cell, gy0, gridW, true);
      bento::hline(renderer, gx0, gy0 + i * cell, gridW, true);
    }
    // Bold X and Y axes through (0,0) -> index 5
    const int axisX = gx0 + 5 * cell + cell / 2;
    const int axisY = gy0 + 5 * cell + cell / 2;
    bento::fillBox(renderer, axisX - 1, gy0, 3, gridW, true);
    bento::fillBox(renderer, gx0, axisY - 1, gridW, 3, true);

    // Quadrant labels in outer corners
    renderer.drawText(UI_10_FONT_ID, gx0 + gridW - 22, gy0 + 3, "I", true, EpdFontFamily::BOLD);
    renderer.drawText(UI_10_FONT_ID, gx0 + 4, gy0 + 3, "II", true, EpdFontFamily::BOLD);
    renderer.drawText(UI_10_FONT_ID, gx0 + 4, gy0 + gridW - 18, "III", true, EpdFontFamily::BOLD);
    renderer.drawText(UI_10_FONT_ID, gx0 + gridW - 26, gy0 + gridW - 18, "IV", true, EpdFontFamily::BOLD);

    // Draw cells
    for (int gy = 0; gy < 11; ++gy) {
      for (int gx = 0; gx < 11; ++gx) {
        const int cx = gx0 + gx * cell;
        const int cy = gy0 + gy * cell;
        const uint8_t st = board[gy][gx];
        if (st == 2) {
          // Hit: bold X
          bento::drawLine(renderer, cx + 4, cy + 4, cx + cell - 4, cy + cell - 4, 2, true);
          bento::drawLine(renderer, cx + cell - 4, cy + 4, cx + 4, cy + cell - 4, 2, true);
        } else if (st == 3) {
          // Miss: small circle
          bento::drawCircle(renderer, cx + cell / 2, cy + cell / 2, std::max(3, cell / 5), true);
        }
      }
    }

    // Highlight active cursor (curX, curY)
    const int selGx = curX + 5;
    const int selGy = 5 - curY;
    bento::drawRoundRect(renderer, gx0 + selGx * cell + 1, gy0 + selGy * cell + 1, cell - 2, cell - 2, 3, 3, true);

    // Bottom buttons: Fire & New Game
    const bento::Box fireBtn{28, h - 116, (w - 68) / 2, 48};
    const bento::Box newBtn{28 + (w - 68) / 2 + 12, h - 116, (w - 68) / 2, 48};
    gameui::drawButton(renderer, fireBtn, won ? "Play Again" : "FIRE!", true, false);
    gameui::drawButton(renderer, newBtn, "New Map", false, false);

    gameui::drawFooter(renderer, "Tap the grid to fire");
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
  }

 private:
  // 0=water, 1=ship, 2=hit, 3=miss
  uint8_t board[11][11]{};
  int curX = 0;
  int curY = 0;
  int hits = 0;
  int shots = 0;
  int totalShipCells = 0;
  bool won = false;
  std::string statusMsg = "Find all 3 hidden ships!";

  static const char* quadrantName(int x, int y) {
    if (x == 0 && y == 0) return "Origin";
    if (x == 0) return "Y-Axis";
    if (y == 0) return "X-Axis";
    if (x > 0 && y > 0) return "Q-I (+,+)";
    if (x < 0 && y > 0) return "Q-II (-,+)";
    if (x < 0 && y < 0) return "Q-III (-,-)";
    return "Q-IV (+,-)";
  }

  void placeShip(int len, uint32_t& seed) {
    for (int attempt = 0; attempt < 80; ++attempt) {
      seed = seed * 1664525u + 1013904223u;
      const bool horiz = (seed & 1u) != 0;
      seed = seed * 1664525u + 1013904223u;
      const int sx = static_cast<int>((seed >> 8) % (horiz ? (11 - len + 1) : 11));
      seed = seed * 1664525u + 1013904223u;
      const int sy = static_cast<int>((seed >> 8) % (horiz ? 11 : (11 - len + 1)));

      bool ok = true;
      for (int k = 0; k < len; ++k) {
        const int gx = horiz ? sx + k : sx;
        const int gy = horiz ? sy : sy + k;
        if (board[gy][gx] != 0) {
          ok = false;
          break;
        }
      }
      if (ok) {
        for (int k = 0; k < len; ++k) {
          const int gx = horiz ? sx + k : sx;
          const int gy = horiz ? sy : sy + k;
          board[gy][gx] = 1;
        }
        totalShipCells += len;
        return;
      }
    }
  }

  void resetBoard() {
    std::memset(board, 0, sizeof(board));
    curX = 0;
    curY = 0;
    hits = 0;
    shots = 0;
    totalShipCells = 0;
    won = false;
    uint32_t seed = static_cast<uint32_t>(millis()) ^ 0x5A3C91E7u;
    placeShip(3, seed);
    placeShip(2, seed);
    placeShip(2, seed);
    statusMsg = "Find all 3 hidden ships!";
  }

  void fireAt(int x, int y) {
    const int gx = x + 5;
    const int gy = 5 - y;
    if (gx < 0 || gx >= 11 || gy < 0 || gy >= 11) return;
    if (board[gy][gx] == 2 || board[gy][gx] == 3) {
      statusMsg = "Already fired there!";
      return;
    }
    ++shots;
    if (board[gy][gx] == 1) {
      board[gy][gx] = 2;
      ++hits;
      if (hits >= totalShipCells) {
        won = true;
        StudyGate::instance().awardGameWinCoins();
        statusMsg = "Fleet Sunk! Star Coins Earned!";
      } else {
        statusMsg = "DIRECT HIT!";
      }
    } else {
      board[gy][gx] = 3;
      statusMsg = "Splash... Miss!";
    }
  }

  bento::Box gridBox(int w, int h) const {
    const int top = gameui::contentTop(renderer) + 104;
    const int size = 11 * std::max(1, std::min((w - 88) / 11, (h - 134 - top) / 11));
    return {(w - size) / 2, top, size, size};
  }

  void handleTap(int tx, int ty) {
    const int w = renderer.getScreenWidth();
    const int h = renderer.getScreenHeight();
    const auto grid = gridBox(w, h);
    const int cell = grid.w / 11;

    if (grid.contains(tx, ty)) {
      const int gx = (tx - grid.x) / cell;
      const int gy = (ty - grid.y) / cell;
      curX = gx - 5;
      curY = 5 - gy;
      if (!won) fireAt(curX, curY);
      requestUpdate();
      return;
    }

    const bento::Box fireBtn{28, h - 116, (w - 68) / 2, 48};
    const bento::Box newBtn{28 + (w - 68) / 2 + 12, h - 116, (w - 68) / 2, 48};
    if (fireBtn.contains(tx, ty)) {
      if (won) resetBoard();
      else fireAt(curX, curY);
      requestUpdate();
    } else if (newBtn.contains(tx, ty)) {
      resetBoard();
      requestUpdate();
    }
  }
};

// ============================================================================
// 3. SAVE-THE-PET SPELLING DUEL (loads /sd/decks/spelling.csv)
// ============================================================================
class SpellingDuelActivity final : public Activity {
 public:
  SpellingDuelActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("SPELLING DUEL", renderer, mappedInput) {}

  static std::unique_ptr<Activity> create(GfxRenderer& r, MappedInputManager& in) {
    return makeUniqueNoThrow<SpellingDuelActivity>(r, in);
  }

  void onEnter() override {
    Activity::onEnter();
    loadWords();
    wordIdx = static_cast<int>(millis() % std::max<size_t>(1, words.size()));
    startWord(wordIdx);
    requestUpdate();
  }

  bool drawsOwnStationeryFrame() const override { return BoardConfig::isSticky(); }

  void loop() override {
    if (!surfaceRevealed()) return;
    if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
      shelf::leave(renderer, mappedInput);
      return;
    }

    int tx = 0, ty = 0;
    if (mappedInput.wasScreenTapped(tx, ty)) {
      if (gameui::handleHeaderTap(renderer, tx, ty)) return;
      if (BoardConfig::isSticky() && stationery::compactBackBox().contains(tx, ty)) {
        shelf::leave(renderer, mappedInput);
        return;
      }
      handleTap(tx, ty);
      return;
    }

    if (roundOver) {
      if (mappedInput.wasReleased(MappedInputManager::Button::Confirm) ||
          mappedInput.wasReleased(MappedInputManager::Button::Right)) {
        startWord((wordIdx + 1) % static_cast<int>(words.size()));
        requestUpdate();
      }
      return;
    }

    if (mappedInput.wasReleased(MappedInputManager::Button::Right)) {
      keyIdx = (keyIdx + 1) % 26;
      requestUpdate();
    } else if (mappedInput.wasReleased(MappedInputManager::Button::Left)) {
      keyIdx = (keyIdx + 25) % 26;
      requestUpdate();
    } else if (mappedInput.wasReleased(MappedInputManager::Button::Down)) {
      keyIdx = (keyIdx + 7) % 26;
      requestUpdate();
    } else if (mappedInput.wasReleased(MappedInputManager::Button::Up)) {
      keyIdx = (keyIdx + 19) % 26;
      requestUpdate();
    } else if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      guessLetter(static_cast<char>('A' + keyIdx));
      requestUpdate();
    }
  }

  void render(RenderLock&&) override {
    const int w = renderer.getScreenWidth();
    const int h = renderer.getScreenHeight();
    renderer.clearScreen();

    char badge[32];
    std::snprintf(badge, sizeof(badge), "Hearts:%d/6  *%u", lives,
                  static_cast<unsigned>(StudyGate::instance().starCoins()));
    gameui::drawHeader(renderer, "Save-the-PET", badge);

    // Draw cute PET face + hearts
    const int petCx = w / 2;
    const int top = gameui::contentTop(renderer);
    const int petCy = top + 38;
    bento::drawCircle(renderer, petCx, petCy, 26, true);
    bento::drawCircle(renderer, petCx, petCy, 25, true);
    // Ears
    bento::drawLine(renderer, petCx - 22, petCy - 14, petCx - 16, petCy - 34, 2, true);
    bento::drawLine(renderer, petCx - 16, petCy - 34, petCx - 6, petCy - 24, 2, true);
    bento::drawLine(renderer, petCx + 22, petCy - 14, petCx + 16, petCy - 34, 2, true);
    bento::drawLine(renderer, petCx + 16, petCy - 34, petCx + 6, petCy - 24, 2, true);
    // Eyes
    bento::fillCircle(renderer, petCx - 9, petCy - 4, 3, true);
    bento::fillCircle(renderer, petCx + 9, petCy - 4, 3, true);
    // Mouth (happy if lives > 2, worried otherwise)
    if (lives > 2) {
      bento::drawLine(renderer, petCx - 6, petCy + 8, petCx, petCy + 12, 2, true);
      bento::drawLine(renderer, petCx, petCy + 12, petCx + 6, petCy + 8, 2, true);
    } else {
      bento::drawLine(renderer, petCx - 6, petCy + 12, petCx + 6, petCy + 12, 2, true);
    }

    // Clue / definition
    int clueY = petCy + 32;
    const std::string clue = "Clue: " + currentHint;
    for (const auto& line : renderer.wrappedText(UI_10_FONT_ID, clue.c_str(), w - 72, 2)) {
      renderer.drawCenteredText(UI_10_FONT_ID, clueY, line.c_str());
      clueY += renderer.getLineHeight(UI_10_FONT_ID);
    }

    // Masked word display
    std::string masked;
    for (char c : currentWord) {
      if (!masked.empty()) masked += ' ';
      if (c < 'A' || c > 'Z' || guessed[c - 'A'] || roundOver) {
        masked += c;
      } else {
        masked += '_';
      }
    }
    gameui::drawCentered(renderer, UI_12_FONT_ID, clueY + 4, masked.c_str(), EpdFontFamily::BOLD);
    gameui::drawCentered(renderer, UI_10_FONT_ID, clueY + 48, statusMsg.c_str(), EpdFontFamily::BOLD);

    // 26-letter A-Z keyboard (7 columns x 4 rows)
    for (int i = 0; i < 26; ++i) {
      const auto b = keyBox(w, h, i);
      char ch[2] = {static_cast<char>('A' + i), '\0'};
      const bool used = guessed[i];
      const bool sel = (!roundOver && keyIdx == i);
      gameui::drawButton(renderer, b, ch, sel, used);
    }

    if (roundOver) {
      const auto nextBtn = nextWordBox(w, h);
      gameui::drawButton(renderer, nextBtn, "Next Word", true, false);
    } else {
      gameui::drawFooter(renderer, "Tap a letter to guess");
    }
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
  }

 private:
  struct Entry {
    std::string word;
    std::string hint;
  };

  std::vector<Entry> words;
  int wordIdx = 0;
  int keyIdx = 0;
  int lives = 6;
  bool roundOver = false;
  bool guessed[26]{};
  std::string currentWord;
  std::string currentHint;
  std::string statusMsg;

  void loadWords() {
    words.clear();
    const std::string csvPath = std::string(sd::decks()) + "/spelling.csv";
    if (Storage.exists(csvPath.c_str())) {
      HalFile f;
      if (Storage.openFileForRead("SPEL", csvPath.c_str(), f)) {
        const size_t sz = std::min<size_t>(f.size(), 32768);
        std::string raw(sz, '\0');
        const size_t got = f.read(reinterpret_cast<uint8_t*>(&raw[0]), sz);
        raw.resize(got);
        f.close();

        size_t pos = 0;
        while (pos < raw.size() && words.size() < 60) {
          size_t nl = raw.find('\n', pos);
          std::string line = (nl == std::string::npos) ? raw.substr(pos) : raw.substr(pos, nl - pos);
          pos = (nl == std::string::npos) ? raw.size() : nl + 1;
          while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
          if (line.empty()) continue;
          size_t comma = line.find(',');
          std::string wPart = (comma == std::string::npos) ? line : line.substr(0, comma);
          std::string hPart = (comma == std::string::npos) ? "Grade 6 Spelling Word" : line.substr(comma + 1);
          std::string clean;
          for (char c : wPart) {
            if (c >= 'a' && c <= 'z') clean += static_cast<char>(c - 'a' + 'A');
            else if (c >= 'A' && c <= 'Z') clean += c;
          }
          if (clean.size() >= 3 && clean.size() <= 14 && clean != "WORD") {
            words.push_back({clean, hPart});
          }
        }
      }
    }

    if (words.empty()) {
      words = {
          {"FRACTION", "Part of a whole number"},
          {"QUOTIENT", "Result of dividing two numbers"},
          {"ECOSYSTEM", "Living & nonliving things in one habitat"},
          {"METAPHOR", "Direct comparison without like or as"},
          {"COORDINATE", "Ordered pair (x, y) on a plane"},
          {"CHLOROPLAST", "Plant cell organelle using sunlight"},
          {"PROPORTION", "Equation showing two equal ratios"},
          {"HYPOTHESIS", "Testable scientific prediction"},
          {"GEOMETRY", "Math of shapes, angles, and space"},
          {"VARIABLE", "Letter standing for an unknown value"},
      };
    }
  }

  void startWord(int idx) {
    wordIdx = idx % static_cast<int>(words.size());
    currentWord = words[wordIdx].word;
    currentHint = words[wordIdx].hint;
    std::memset(guessed, 0, sizeof(guessed));
    lives = 6;
    roundOver = false;
    statusMsg = "Spell the word to save your PET!";
  }

  void guessLetter(char c) {
    if (roundOver || c < 'A' || c > 'Z') return;
    if (guessed[c - 'A']) return;
    guessed[c - 'A'] = true;

    if (currentWord.find(c) != std::string::npos) {
      bool allFound = true;
      for (char ch : currentWord) {
        if (ch >= 'A' && ch <= 'Z' && !guessed[ch - 'A']) {
          allFound = false;
          break;
        }
      }
      if (allFound) {
        roundOver = true;
        StudyGate::instance().awardGameWinCoins();
        statusMsg = "PET Saved! Star Coins Earned!";
      } else {
        statusMsg = "Good letter!";
      }
    } else {
      --lives;
      if (lives <= 0) {
        roundOver = true;
        statusMsg = "Out of hearts! Word: " + currentWord;
      } else {
        statusMsg = "Not in word. Try again!";
      }
    }
  }

  static bento::Box keyBox(int w, int h, int index) {
    constexpr int pad = 32, gap = 6, height = 48;
    const int width = (w - pad * 2 - gap * 6) / 7;
    return {pad + (index % 7) * (width + gap), h - 300 + (index / 7) * (height + gap), width, height};
  }

  static bento::Box nextWordBox(int w, int h) { return {w / 2 - 78, h - 72, 156, 48}; }

  void handleTap(int tx, int ty) {
    const int w = renderer.getScreenWidth();
    const int h = renderer.getScreenHeight();
    if (roundOver) {
      if (nextWordBox(w, h).contains(tx, ty)) {
        startWord((wordIdx + 1) % static_cast<int>(words.size()));
        requestUpdate();
      }
      return;
    }
    for (int i = 0; i < 26; ++i) {
      const auto b = keyBox(w, h, i);
      if (b.contains(tx, ty)) {
        keyIdx = i;
        guessLetter(static_cast<char>('A' + i));
        requestUpdate();
        return;
      }
    }
  }
};

// ============================================================================
// 4. SPY CIPHER DECODER (Caesar Shift, Binary, & Morse Code)
// ============================================================================
class SpyCipherActivity final : public Activity {
 public:
  SpyCipherActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("SPY CIPHER", renderer, mappedInput) {}

  static std::unique_ptr<Activity> create(GfxRenderer& r, MappedInputManager& in) {
    return makeUniqueNoThrow<SpyCipherActivity>(r, in);
  }

  void onEnter() override {
    Activity::onEnter();
    idx = static_cast<int>(millis() % kCount);
    sel = 0;
    solvedCount = 0;
    feedback = "Decode the secret spy message!";
    requestUpdate();
  }

  bool drawsOwnStationeryFrame() const override { return BoardConfig::isSticky(); }

  void loop() override {
    if (!surfaceRevealed()) return;
    if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
      shelf::leave(renderer, mappedInput);
      return;
    }

    int tx = 0, ty = 0;
    if (mappedInput.wasScreenTapped(tx, ty)) {
      if (gameui::handleHeaderTap(renderer, tx, ty)) return;
      if (BoardConfig::isSticky() && stationery::compactBackBox().contains(tx, ty)) {
        shelf::leave(renderer, mappedInput);
        return;
      }
      const int w = renderer.getScreenWidth();
      for (int i = 0; i < 4; ++i) {
        const auto b = choiceBox(w, i);
        if (b.contains(tx, ty)) {
          sel = i;
          submitChoice();
          return;
        }
      }
      return;
    }

    if (mappedInput.wasReleased(MappedInputManager::Button::Up) ||
        mappedInput.wasReleased(MappedInputManager::Button::Left)) {
      sel = (sel + 3) % 4;
      requestUpdate();
    } else if (mappedInput.wasReleased(MappedInputManager::Button::Down) ||
               mappedInput.wasReleased(MappedInputManager::Button::Right)) {
      sel = (sel + 1) % 4;
      requestUpdate();
    } else if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      submitChoice();
    }
  }

  void render(RenderLock&&) override {
    const int w = renderer.getScreenWidth();
    renderer.clearScreen();

    char badge[32];
    std::snprintf(badge, sizeof(badge), "Solved:%d  *%u", solvedCount,
                  static_cast<unsigned>(StudyGate::instance().starCoins()));
    gameui::drawHeader(renderer, "Spy Cipher", badge);

    const Puzzle& p = kPuzzles[idx];
    const int top = gameui::contentTop(renderer);
    gameui::drawCentered(renderer, UI_10_FONT_ID, top, p.modeLabel, EpdFontFamily::BOLD);

    // Encoded message card
    bento::drawRoundRect(renderer, 34, top + 34, w - 68, 86, stationery::cornerRadius, 2, true);
    gameui::drawCentered(renderer, UI_12_FONT_ID, top + 42, p.encoded, EpdFontFamily::BOLD);
    gameui::drawCentered(renderer, UI_10_FONT_ID, top + 84, p.hint);

    gameui::drawCentered(renderer, UI_10_FONT_ID, top + 132, feedback.c_str(), EpdFontFamily::BOLD);

    // 4 Choice buttons
    for (int i = 0; i < 4; ++i) {
      const auto b = choiceBox(w, i);
      gameui::drawButton(renderer, b, p.choices[i], sel == i, false);
    }

    gameui::drawFooter(renderer, "Choose the decoded message");
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
  }

 private:
  struct Puzzle {
    const char* modeLabel;
    const char* encoded;
    const char* hint;
    const char* choices[4];
    int correct;
  };

  static constexpr int kCount = 9;
  static constexpr Puzzle kPuzzles[kCount] = {
      {"CAESAR SHIFT (+1)", "T U B S", "Shift each letter back 1 (B->A)", {"STAR", "TUBS", "STEP", "SHIP"}, 0},
      {"CAESAR SHIFT (+2)", "O C V J", "Shift each letter back 2 (C->A)", {"MATH", "PATH", "MYTH", "MOTH"}, 0},
      {"CAESAR SHIFT (+3)", "F R G H", "Shift each letter back 3 (D->A)", {"CODE", "CORE", "CAVE", "CUBE"}, 0},
      {"BINARY (BASE-2)", "0 1 1 0 1", "8 + 4 + 0 + 1 = ?", {"13", "11", "14", "9"}, 0},
      {"BINARY (BASE-2)", "1 0 1 1 0", "16 + 0 + 4 + 2 + 0 = ?", {"22", "20", "18", "26"}, 0},
      {"BINARY (BASE-2)", "1 1 0 0 0", "16 + 8 = ?", {"24", "12", "20", "28"}, 0},
      {"MORSE CODE", "...  ---  ...", "S=...   O=---", {"SOS", "SUN", "SKY", "SPY"}, 0},
      {"MORSE CODE", "---  .--  .-..", "O=---  W=.--  L=.-..", {"OWL", "OIL", "OAK", "ORB"}, 0},
      {"MORSE CODE", "--  .-  .--.", "M=--  A=.-  P=.--.", {"MAP", "MAT", "MAN", "MAX"}, 0},
  };

  int idx = 0;
  int sel = 0;
  int solvedCount = 0;
  std::string feedback;

  bento::Box choiceBox(int w, int index) const {
    return {34, gameui::contentTop(renderer) + 174 + index * 58, w - 68, 48};
  }

  void submitChoice() {
    if (sel == kPuzzles[idx].correct) {
      ++solvedCount;
      StudyGate::instance().awardGameWinCoins();
      idx = (idx + 1) % kCount;
      sel = 0;
      feedback = "Decoded! Star Coins Earned! Next cipher:";
    } else {
      feedback = "Wrong decode! Check the hint and retry.";
    }
    requestUpdate();
  }
};

}  // namespace hellosticky
