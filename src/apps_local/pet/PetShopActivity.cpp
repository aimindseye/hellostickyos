#include "PetShopActivity.h"

#include <algorithm>
#include <string>

#include "PetScreens.h"
#include "hellosticky/stationery_shell.h"
#include "hellosticky/study_gate.h"

namespace paper = hellosticky::stationery;
using hellosticky::bento::Box;

namespace {
constexpr const char* categories[] = {"Food", "Accessories", "Furniture"};
constexpr unsigned foodOffer = pet::OBJECT_COUNT;
constexpr int rowTop = paper::headerBottom + 81;
constexpr int rowPitch = 59;
static_assert(pet::OBJECT_COUNT == hellosticky::petShopItemCount);

Box rowBox(int width, int index) {
  return {paper::contentInset, rowTop + index * rowPitch, width - 2 * paper::contentInset, rowPitch - 7};
}

Box pageBox(int width, int height, bool next) {
  return {next ? width - paper::contentInset - 96 : paper::contentInset, height - 91, 96, 44};
}

const char* offerName(unsigned item) { return item == foodOffer ? "One meal" : petui::objectName(item); }
}

void PetShopActivity::onEnter() {
  Activity::onEnter();
  requestUpdate();
}

bool PetShopActivity::owned(unsigned item) const {
  return item != foodOffer &&
         (pet::owns(profile, item) || hellosticky::StudyGate::instance().purchasedPetItem(item));
}

unsigned PetShopActivity::price(unsigned item) const {
  if (item == foodOffer) return 5;
  const auto slot = pet::objectSlot(item);
  return slot == 1 || slot == 2 ? 15 : 25;
}

void PetShopActivity::openCategory(int index) {
  category = static_cast<Category>(index + 1);
  selected = 0;
  status = nullptr;
  offers.clear();
  if (category == Category::Food) {
    offers.push_back(foodOffer);
  } else {
    for (unsigned slot = 0; slot < pet::SLOT_COUNT; ++slot) {
      const bool accessory = slot == 1 || slot == 2;
      if (accessory != (category == Category::Accessories)) continue;
      for (unsigned i = 0; i < pet::OBJECTS_PER_SLOT; ++i) {
        const unsigned item = pet::objectAt(slot, i);
        if (pet::objectAvailable(item)) offers.push_back(item);
      }
    }
  }
  requestUpdate();
}

void PetShopActivity::chooseOffer(int row) {
  if (category == Category::List) {
    openCategory(row);
    return;
  }
  status = nullptr;
  if (owned(offers[row])) {
    status = "You already own this.";
  } else {
    offerToBuy = row;
  }
  requestUpdate();
}

void PetShopActivity::purchase() {
  const auto item = offers[offerToBuy];
  auto& gate = hellosticky::StudyGate::instance();
  const auto result = item == foodOffer ? gate.buyPetMeal(price(item)) : gate.buyPetItem(item, price(item));
  using Result = hellosticky::PetPurchase;
  switch (result) {
    case Result::Purchased:
      status = item == foodOffer ? "Meal added. Use it in Care." : "Added. Find it in Decorate.";
      offerToBuy = -1;
      break;
    case Result::AlreadyOwned: status = "You already own this."; offerToBuy = -1; break;
    case Result::InsufficientCoins: status = "You need more Star Coins."; break;
    case Result::Unavailable: status = "Could not save the purchase."; break;
  }
  requestUpdate();
}

void PetShopActivity::back() {
  status = nullptr;
  if (offerToBuy >= 0) {
    offerToBuy = -1;
  } else if (category != Category::List) {
    selected = static_cast<int>(category) - 1;
    category = Category::List;
  } else {
    finish();
    return;
  }
  requestUpdate();
}

int PetShopActivity::rowCount() const { return category == Category::List ? 3 : static_cast<int>(offers.size()); }

int PetShopActivity::rowsPerPage() const {
  return std::max(1, (renderer.getScreenHeight() - 144 - rowTop) / rowPitch);
}

void PetShopActivity::loop() {
  if (!surfaceRevealed()) return;
  RenderLock lock(*this);
  using Button = MappedInputManager::Button;
  const int w = renderer.getScreenWidth(), h = renderer.getScreenHeight();
  int x = 0, y = 0;
  const bool tap = mappedInput.wasScreenTapped(x, y);
  if (tap && paper::homeBox(w).contains(x, y)) {
    activityManager.goHome();
    return;
  }
  if (mappedInput.wasReleased(Button::Back) || (tap && paper::backBox().contains(x, y))) {
    back();
    return;
  }
  const bool confirm = mappedInput.wasReleased(Button::Confirm);
  if (offerToBuy >= 0) {
    if (confirm || (tap && rowBox(w, 2).contains(x, y))) purchase();
    return;
  }
  if (!rowCount()) return;
  if (confirm) {
    chooseOffer(selected);
    return;
  }
  const bool up = mappedInput.wasReleased(Button::Up), down = mappedInput.wasReleased(Button::Down);
  const int perPage = rowsPerPage(), first = selected / perPage * perPage;
  if (up || down) {
    selected = std::clamp(selected + (down ? 1 : -1), 0, rowCount() - 1);
  } else if (tap) {
    if (first > 0 && pageBox(w, h, false).contains(x, y)) selected = first - perPage;
    else if (first + perPage < rowCount() && pageBox(w, h, true).contains(x, y)) selected = first + perPage;
    else {
      for (int i = 0; i < perPage && first + i < rowCount(); ++i) {
        if (!rowBox(w, i).contains(x, y)) continue;
        selected = first + i;
        chooseOffer(selected);
        return;
      }
      return;
    }
  } else {
    return;
  }
  status = nullptr;
  requestUpdate();
}

void PetShopActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const int w = renderer.getScreenWidth(), h = renderer.getScreenHeight();
  paper::header(renderer, "Star Coin Shop", category == Category::List ? "‹ PET" : "‹ Back");
  const auto balance = std::to_string(hellosticky::StudyGate::instance().starCoins()) + " Star Coins";
  renderer.drawCenteredText(paper::titleFont, paper::headerBottom + 23, balance.c_str(), true, EpdFontFamily::BOLD);
  if (offerToBuy >= 0) {
    const auto item = offers[offerToBuy];
    const auto title = renderer.truncatedText(paper::titleFont, offerName(item), w - 2 * paper::contentInset);
    renderer.drawCenteredText(paper::titleFont, rowTop, title.c_str());
    const auto label = "Buy for " + std::to_string(price(item)) + " coins";
    paper::button(renderer, rowBox(w, 2), label.c_str());
  } else {
    const int perPage = rowsPerPage(), first = selected / perPage * perPage;
    for (int i = 0; i < perPage && first + i < rowCount(); ++i) {
      if (category == Category::List) {
        paper::button(renderer, rowBox(w, i), categories[first + i]);
        continue;
      }
      const auto item = offers[first + i];
      const auto detail = owned(item) ? std::string("Owned") : std::to_string(price(item)) + " coins";
      const auto box = rowBox(w, i);
      const int textY = box.y + (box.h - renderer.getLineHeight(paper::labelFont)) / 2;
      const int detailWidth = renderer.getTextWidth(paper::labelFont, detail.c_str(), EpdFontFamily::BOLD);
      const auto title = renderer.truncatedText(paper::labelFont, offerName(item), box.w - detailWidth - 34);
      renderer.drawRoundedRect(box.x, box.y, box.w, box.h, mappedInput.hasTouch() || first + i != selected ? 1 : 3,
                               8, true);
      renderer.drawText(paper::labelFont, box.x + 10, textY, title.c_str());
      renderer.drawText(paper::labelFont, box.x + box.w - detailWidth - 11, textY, detail.c_str(), true,
                        EpdFontFamily::BOLD);
    }
    if (first > 0) paper::button(renderer, pageBox(w, h, false), "‹ Prev");
    if (first + perPage < rowCount()) paper::button(renderer, pageBox(w, h, true), "Next ›");
  }
  if (status) {
    const auto fitted = renderer.truncatedText(paper::labelFont, status, w - 2 * paper::contentInset);
    renderer.drawCenteredText(paper::labelFont, h - 128, fitted.c_str());
  }
  renderer.displayBuffer();
}
