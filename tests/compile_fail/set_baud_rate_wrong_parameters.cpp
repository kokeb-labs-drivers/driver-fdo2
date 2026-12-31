// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Kokeb Labs
/**
 * @file set_baud_rate_wrong_parameters.cpp
 * @brief Must NOT compile: a `SetBaudRate` hook with the wrong parameters is a mistake, not "no
 * hook" (handbook KB-CPP20-007).
 *
 * EXPECT: SetBaudRate hook must be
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
  bool SetBaudRate() noexcept {
    return true;
  }
};

int main() {
  WrongHookPort port;
  fdo2::FDO2<WrongHookPort> sensor(port);
  return static_cast<int>(sensor.EnsureInitialized().error);
}
