#pragma once
#include <functional>
#include "picker_list.h"

namespace pweb {

class ListServer {
 public:
  struct Saved {
    int n, list;
  };
  using Provider = std::function<String(int)>;
  using Lister = std::function<String()>;
  using Receiver = std::function<Saved(const String&, int, const String&)>;

  bool start(Provider, Lister, Receiver) { return false; }
  bool startHome(Preferences&, const char*, Provider, Lister, Receiver) { return false; }
  bool home() const { return false; }
  const char* homeUrl() const { return ""; }
  const char* ipUrl() const { return ""; }
  void stop() {}
  void loop() {}
  bool received() const { return false; }
  void clearReceived() {}
  int lastCount() const { return 0; }
};

}  // namespace pweb
