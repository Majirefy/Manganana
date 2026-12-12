#include "platform/haptics.hpp"

#ifdef __linux__
#include <atomic>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include <thread>
#endif

namespace manganana::platform {
#ifdef __linux__
namespace {
struct Rumble {
  int fd = -1;
  int effect = -1;
  int enable_fd = -1;
};
std::atomic<unsigned> pulseGeneration{0};

Rumble& rumbleState() {
  static Rumble r = [] {
    Rumble out;
    out.enable_fd = open(
        "/sys/devices/platform/rocknix-singleadc-joypad/rumble_enable", O_WRONLY);
    if (out.enable_fd >= 0) (void)write(out.enable_fd, "1", 1);
    for (int i = 0; i < 32 && out.fd < 0; ++i) {
      char path[64];
      std::snprintf(path, sizeof path, "/dev/input/event%d", i);
      int fd = open(path, O_RDWR | O_NONBLOCK);
      if (fd < 0) continue;
      struct ff_effect e {};
      e.type = FF_RUMBLE;
      e.id = -1;
      e.replay.length = 40;
      e.u.rumble.strong_magnitude = 0xFFFF;
      e.u.rumble.weak_magnitude = 0xFFFF;
      // Some RK3568 kernels report an empty EV_FF bitmap even though
      // FF_RUMBLE uploads successfully, so probe by attempting the upload.
      if (ioctl(fd, EVIOCSFF, &e) == 0) {
        out.fd = fd;
        out.effect = e.id;
        break;
      }
      close(fd);
    }
    return out;
  }();
  return r;
}
}  // namespace
#endif

void pulseHaptic(int milliseconds) {
  if (milliseconds <= 0) return;
#ifdef __linux__
  Rumble& r = rumbleState();
  if (r.fd >= 0 && r.effect >= 0) {
    if (r.enable_fd >= 0) (void)write(r.enable_fd, "1", 1);
    struct input_event ev {};
    ev.type = EV_FF;
    ev.code = static_cast<unsigned short>(r.effect);
    ev.value = 1;
    (void)write(r.fd, &ev, sizeof ev);
    const unsigned gen = ++pulseGeneration;
    std::thread([fd = r.fd, effect = r.effect, gen] {
      usleep(50 * 1000);
      if (pulseGeneration.load() != gen) return;
      struct input_event stop {};
      stop.type = EV_FF;
      stop.code = static_cast<unsigned short>(effect);
      stop.value = 0;
      (void)write(fd, &stop, sizeof stop);
    }).detach();
    return;
  }
  std::thread([milliseconds] {
    int fd = open("/sys/devices/platform/rocknix-singleadc-joypad/rumble_enable",
                  O_WRONLY);
    if (fd < 0) return;
    (void)write(fd, "1", 1);
    usleep(static_cast<useconds_t>(milliseconds) * 1000);
    (void)write(fd, "0", 1);
    close(fd);
  }).detach();
#else
  (void)milliseconds;
#endif
}
}  // namespace manganana::platform
