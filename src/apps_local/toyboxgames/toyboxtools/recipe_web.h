#pragma once
#include "tools_ui.h"

namespace rweb {

class RecipeServer {
 public:
  bool start() { return false; }
  bool startHome(Preferences&, const char*) { return false; }
  bool home() const { return false; }
  const char* homeUrl() const { return ""; }
  const char* ipUrl() const { return ""; }
  void stop() {}
  void loop() {}
  bool received() const { return false; }
  void clearReceived() {}
  bool hasClient() const { return false; }
  const char* recipeName() const { return ""; }
};

}  // namespace rweb
