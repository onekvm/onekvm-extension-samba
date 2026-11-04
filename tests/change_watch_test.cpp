#include "../src/change_watch.hpp"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <poll.h>

int main() {
  char directory[] = "/tmp/onekvm-samba-watch-XXXXXX";
  assert(mkdtemp(directory));
  const std::filesystem::path root(directory);
  std::filesystem::create_directories(root / "state");
  std::filesystem::create_directories(root / "config");
  ChangeWatch watch(root / "state", root / "config");
  assert(watch.Fd() >= 0);
  auto ready = [&] {
    pollfd descriptor{watch.Fd(), POLLIN, 0};
    assert(poll(&descriptor, 1, 1000) == 1);
    return watch.Drain();
  };
  std::ofstream(root / "state" / "other.json") << "unrelated";
  assert(ready() == ChangeWatch::None);
  std::ofstream(root / "state" / "pending") << "complete state";
  std::filesystem::rename(root / "state" / "pending", root / "state" / "samba.json");
  assert(ready() & ChangeWatch::State);
  std::ofstream(root / "config" / "pending") << "complete config";
  std::filesystem::rename(root / "config" / "pending", root / "config" / "config.json");
  assert(ready() & ChangeWatch::Config);
  std::filesystem::remove(root / "state" / "samba.json");
  assert(ready() & ChangeWatch::State);
  std::filesystem::remove_all(root);
}
