// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Kokeb Labs
/**
 * @file now_us_wrong_parameters.cpp
 * @brief Must NOT compile: a `NowUs` hook with the wrong parameters is a mistake, not "no hook"
 * (handbook KB-CPP20-007).
 *
 * EXPECT: NowUs hook must be
 */
#include <cstddef>
#include <cstdint>

#include "fdo2.hpp"

class WrongHookPort : public fdo2::UartInterface<WrongHookPort> {
public:
  bool EnsureInitialized() noexcept {
    return true;
  }
  bool Write(const uint8_t*, std::size_t) noexcept {
    return true;
  }
  std::size_t Read(uint8_t*, std::size_t, uint32_t) noexcept {
    return 0;
  }
  bool FlushInput() noexcept {
    return true;
  }
  void DelayUs(uint32_t us) noexcept {
    static_cast<void>(us);
  }
  uint32_t NowUs(int channel) noexcept {
    return static_cast<uint32_t>(channel);
  }
};

int main() {
  WrongHookPort port;
  fdo2::FDO2<WrongHookPort> sensor(port);
  return static_cast<int>(sensor.EnsureInitialized().error);
}
