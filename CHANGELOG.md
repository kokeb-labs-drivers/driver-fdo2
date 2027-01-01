# Changelog

All notable changes to this repository are listed here. Versions follow [Semantic Versioning](https://semver.org/).
Entries under **Breaking** need source changes in code that used the affected API; any of them calls for a major
version bump (a minor bump before 1.0).

## [Unreleased]

### Breaking

- A `GpioSet()`, `NowUs()`, `SetBaudRate()` or `Log()` hook with the wrong parameters is a compile error. It was
  taken for a missing hook and never called. A port with such a member under a hook's name must correct its
  signature or rename it.

### Added

- Tests of the register and table values, limits and edges. Mutation testing is now a check of the CI gate at
  the standard level (80 % kill rate); mutants that cannot change behaviour are listed with their reason in
  `_config/mutation-equivalents.yml`.
- First version: a C++20 driver for the PyroScience FDO2-G2 and the legacy FDO2 optical oxygen modules on UART.
  - Start-up, `#MOXY` and `#MRAW` measurements, the oxygen fraction from the module's pressure, identity and
    capabilities by firmware revision.
  - A status policy (`Datasheet` by default, `Documented`) and plausibility windows.
  - Calibration (zero, high, air), the checksum, the baud rate, the broadcast stream, the measurement mode and the
    user memory. Every command that writes flash needs `allow_persistent_writes` and is counted against
    `max_flash_writes`; none is ever repeated.
  - Blocking calls and start calls with `Poll()`, with or without a clock in the port.
  - A host example and ESP-IDF examples (blocking and non-blocking).
- Flash-write guard: every flash command is preceded by a `#VERS` identity check, and `#CALO` and `#CAHI` by a
  `#MOXY` reading that must be good, warmed up and near the value to store (`Config::cal_window_pct`,
  `cal_window_min_mhpa`, `Error::NotReady`). `FlashWritePending()` and `StreamSilentMs()` observers.
- `Resync()` tries both checksum settings at each rate.
- A host test of the ESP32 example port against stubs of the ESP-IDF headers.
- Not verified on hardware.
- Declares its hardware level in `driver.yml` (`hardware.level: H0`, host model only) and in the README badge; nothing
  in this driver is verified on a chip.

### Changed

- The ESP32 examples build with espidf-tools v1.1.0, which takes ESP-IDF v5.5.7 (Mbed TLS 3.6.8 security fixes) instead
  of the moving `release/v5.5`; the CI container has the same commit.
- **plan-driver skill: the driver stands on its own.** The plan no longer surveys kb-core or proposes
  concepts to it; section 5 lists what the driver asks of its own port and board instead.
- `CalibrateHigh()` accepts 10 to 2000 hPa.
- `Deinitialize()` returns `Busy` while a flash write is pending; `PowerCycle()` waits for it; an aborted or failed
  `EnsureInitialized()` leaves the driver uninitialised so the next call identifies the module again.
- An unexpected `#ERRO` on a flash write leaves the state `StateUnknown`.
- The reference circuit for a 5 V controller uses a 10 kOhm and 12 kOhm divider (3.0 V at 5.5 V on RXD, below the
  3.3 V maximum).
- Takes driver-template #45: `tools/preflight.sh --container` also runs the ESP32 example builds and the MISRA scan, and
  the host tests accept the GCC 10 floor.
- Builds and passes its tests with the declared compiler floor, GCC 10 and Clang 13 (`language.compilers`), as the
  weekly floor job checks.
- The `_u8`, `_u16` and `_u32` literal operators are `constexpr` instead of `consteval` on Clang 13 (Clang 13 leaves a
  consteval call in a template member unevaluated and then fails to link); a literal that does not fit is still a
  compile error where it is a constant expression, and traps where it is not. Other compilers are unchanged.
- Byte and character conversions use `detail::BitCast`, which is `std::bit_cast` where the standard library has it and
  the same-size integer conversion on GCC 10 and Clang 13.

### Fixed

- `#MOXY` is documented without an argument (the examples showed `#MOXY 1`).
- Getters no longer return the value of an earlier call after a failed one; `Resync()` no longer overwrites the stored
  identity and works in `StateUnknown` while streaming.
- `EncodeCommand()` and `FindCommand()` no longer read outside their tables.
- The ESP32 example runs with the default power pin -1.
- The ESP32 examples list the `esp_timer` component they include.
- Characters are no longer used as numbers in the protocol layer (MISRA C++:2023 Rule 7.0.3).
- docs/datasheets.yml states the document number, revision and date that the document prints, and says `none printed`
  where it prints none.
