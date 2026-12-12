#pragma once
#include <string>
namespace manganana::platform {
struct DeviceStatus {
  int battery = 82;
  bool charging = false;
  std::string time = "20:41";
};
DeviceStatus readDeviceStatus();
}
