#include "platform/screen_control.hpp"

#ifdef __linux__
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <string>
#endif

namespace manganana::platform {
void setBacklightPercent(int percent) {
#ifdef __linux__
  percent = std::clamp(percent, 0, 100);
  for (int i = 0; i < 2; ++i) {
    char dir[64];
    std::snprintf(dir, sizeof dir, "/sys/class/backlight/backlight%d", i);
    std::ifstream max_in(std::string(dir) + "/max_brightness");
    int max_value = 0;
    if (!(max_in >> max_value) || max_value <= 0) continue;
    const int value = std::max(1, max_value * percent / 100);
    std::ofstream out(std::string(dir) + "/brightness",
                      std::ios::binary | std::ios::trunc);
    if (out) out << value << '\n';
  }
#else
  (void)percent;
#endif
}

}  // namespace manganana::platform
