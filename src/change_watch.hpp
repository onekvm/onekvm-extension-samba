#pragma once

#include <sys/inotify.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>
#include <string>
#include <utility>

// Watch parent directories so atomic replacement does not detach a watch.
class ChangeWatch {
 public:
  enum Change { None = 0, State = 1, Config = 2, Overflow = 4 };

  ChangeWatch(std::string state_dir, std::string config_dir)
      : state_dir_(std::move(state_dir)), config_dir_(std::move(config_dir)),
        fd_(inotify_init1(IN_CLOEXEC | IN_NONBLOCK)) { Arm(); }
  ~ChangeWatch() { if (fd_ >= 0) close(fd_); }
  ChangeWatch(const ChangeWatch &) = delete;
  ChangeWatch &operator=(const ChangeWatch &) = delete;
  int Fd() const { return fd_; }

  void Arm() {
    if (fd_ < 0) return;
    constexpr auto mask = IN_CLOSE_WRITE | IN_MOVED_TO | IN_DELETE |
                          IN_DELETE_SELF | IN_MOVE_SELF;
    state_ = inotify_add_watch(fd_, state_dir_.c_str(), mask);
    config_ = inotify_add_watch(fd_, config_dir_.c_str(), mask);
  }

  int Drain() {
    int changed = None;
    alignas(inotify_event) char buffer[8192];
    for (;;) {
      const ssize_t length = read(fd_, buffer, sizeof(buffer));
      if (length < 0 && errno == EINTR) continue;
      if (length <= 0) break;
      for (std::size_t offset = 0; offset + sizeof(inotify_event) <= static_cast<std::size_t>(length);) {
        const auto *event = reinterpret_cast<const inotify_event *>(buffer + offset);
        const auto next = offset + sizeof(*event) + event->len;
        if (next > static_cast<std::size_t>(length)) { changed |= Overflow; break; }
        if (event->mask & (IN_Q_OVERFLOW | IN_DELETE_SELF | IN_MOVE_SELF | IN_IGNORED)) changed |= Overflow;
        if (event->len && event->wd == state_ && std::strcmp(event->name, "samba.json") == 0) changed |= State;
        if (event->len && event->wd == config_ && std::strcmp(event->name, "config.json") == 0) changed |= Config;
        offset = next;
      }
    }
    return changed;
  }

 private:
  std::string state_dir_, config_dir_;
  int fd_, state_ = -1, config_ = -1;
};
