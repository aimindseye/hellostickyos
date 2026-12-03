#pragma once

#include <vector>

#include "activities/Activity.h"
#include "PetState.h"

class PetShopActivity final : public Activity {
 public:
  PetShopActivity(GfxRenderer& renderer, MappedInputManager& input, const pet::Profile& profile)
      : Activity("PetShop", renderer, input), profile(profile) {}

  bool drawsOwnStationeryFrame() const override { return true; }
  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  enum class Category { List, Food, Accessories, Furniture };
  const pet::Profile& profile;
  Category category = Category::List;
  std::vector<unsigned> offers;
  int selected = 0;
  int offerToBuy = -1;
  const char* status = nullptr;

  void openCategory(int index);
  void chooseOffer(int row);
  void purchase();
  void back();
  int rowCount() const;
  int rowsPerPage() const;
  unsigned price(unsigned item) const;
  bool owned(unsigned item) const;
};
