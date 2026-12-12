#include "platform/device_status.hpp"

#include <ctime>

#ifdef __linux__
#include <fstream>
#include <string>
#endif

namespace manganana::platform {
namespace {
#ifdef __linux__
bool readInt(const char* path, int& out) {
  std::ifstream in(path);
  if (!in) return false;
  in >> out;
  return !in.fail();
}
std::string readLine(const char* path) {
  std::ifstream in(path);
  std::string s;
  if (in) std::getline(in, s);
  return s;
}
#endif
}

DeviceStatus readDeviceStatus() {
  DeviceStatus s;
  std::time_t now = std::time(nullptr);
  std::tm tm{};
#ifdef _WIN32
  localtime_s(&tm, &now);
#else
  localtime_r(&now, &tm);
#endif
  char buf[16];
  if (std::strftime(buf, sizeof buf, "%H:%M", &tm)) s.time = buf;
#ifdef __linux__
  int pct = 0;
  if (readInt("/sys/class/power_supply/battery/capacity", pct)) {
    s.battery = pct < 0 ? 0 : (pct > 100 ? 100 : pct);
    const std::string state = readLine("/sys/class/power_supply/battery/status");
    s.charging = state.rfind("Charg", 0) == 0 || state == "Full";
  }
#endif
  return s;
}
}
