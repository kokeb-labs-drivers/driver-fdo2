// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Kokeb Labs
/**
 * @file test_documented.cpp
 * @brief The documented figures and limits: configuration defaults and window ends
 * (configuration.md), the calibration guard's window, the measurement plausibility limits, and
 * what a driver that was never started refuses.
 */
#include <array>

#include "fixtures.hpp"

using fdo2::Config;
using fdo2::Error;

namespace {

bool Accepts(void (*change)(Config&)) {
  Config c{};
  change(c);
  return fdo2::Validate(c) == Error::Ok;
}

/// A zero or high calibration with the module measuring `o2_hpa`, on a warm sensor.
Error Calibrate(double o2_hpa, int32_t standard_mhpa) {
  fx::Rig r(fx::Permissive());
  CHECK(r.Start() == Error::Ok);
  fx::WarmUp(r, o2_hpa);
  return (standard_mhpa == 0) ? r.drv.CalibrateZero(300).error
                              : r.drv.CalibrateHigh(standard_mhpa, 300).error;
}

/// One measurement of the scenario `change` sets up.
Error Measure(const Config& config, void (*change)(fdo2_test::Scenario&)) {
  fx::Rig r(config);
  CHECK(r.Start() == Error::Ok);
  change(r.port.module.scenario);
  return r.drv.MeasureRaw().error;
}

} // namespace

TEST_CASE("documented: the configuration defaults are those of configuration.md") {
  const Config c{};
  CHECK(c.family == fdo2::Family::Fdo2G2);
  CHECK_EQ(c.baud, 19'200U);
  CHECK_EQ(c.power_up_ms, 1500U);
  CHECK_EQ(c.command_ms, 100U);
  CHECK_EQ(c.measurement_ms, 300U);
  CHECK_EQ(c.calibration_ms, 10'000U);
  CHECK_EQ(c.flash_ms, 2000U);
  CHECK_EQ(c.logo_ms, 1100U);
  CHECK_EQ(c.margin_ms, 50U);
  CHECK_EQ(c.power_off_ms, 500U);
  CHECK_EQ(c.retries, 1U);
  CHECK(c.crc == fdo2::CrcMode::Auto);
  CHECK(c.status_policy == fdo2::StatusPolicy::Datasheet);
  CHECK(c.strict_spacing && c.ignore_lf && c.erro_without_crc);
  CHECK(c.broadcast == fdo2::BroadcastPolicy::Refuse);
  CHECK_EQ(c.broadcast_listen_ms, 0U);
  CHECK(!c.allow_persistent_writes);
  CHECK_EQ(c.max_flash_writes, 8U);
  CHECK_EQ(c.min_steady_s, 300U);
  CHECK_EQ(c.cal_window_pct, 20U);
  CHECK_EQ(c.cal_window_min_mhpa, 5000);
  CHECK_EQ(c.o2_min_mhpa, -5000);
  CHECK_EQ(c.o2_max_mhpa, 2'100'000);
  CHECK_EQ(c.temp_min_mc, -20'000);
  CHECK_EQ(c.temp_max_mc, 70'000);
  CHECK_EQ(c.pressure_min_ubar, 250'000);
  CHECK_EQ(c.pressure_max_ubar, 1'200'000);
  CHECK_EQ(c.humidity_max_mpct, 100'000);
  CHECK_EQ(c.pressure_reference_ubar, 0);
}

TEST_CASE("documented: the ends of the calibration window and of the plausibility windows") {
  CHECK(Accepts([](Config& c) { c.cal_window_pct = 1; }));
  CHECK(Accepts([](Config& c) { c.cal_window_pct = 100; }));
  CHECK(!Accepts([](Config& c) { c.cal_window_pct = 0; }));
  CHECK(!Accepts([](Config& c) { c.cal_window_pct = 101; }));
  CHECK(Accepts([](Config& c) { c.cal_window_min_mhpa = 1000; }));
  CHECK(Accepts([](Config& c) { c.cal_window_min_mhpa = 50'000; }));
  CHECK(!Accepts([](Config& c) { c.cal_window_min_mhpa = 999; }));
  CHECK(!Accepts([](Config& c) { c.cal_window_min_mhpa = 50'001; }));
  CHECK(Accepts([](Config& c) { c.o2_min_mhpa = 0; }));
  CHECK(Accepts([](Config& c) { c.pressure_min_ubar = 1; }));
  CHECK(Accepts([](Config& c) { c.humidity_max_mpct = 1; }));
  CHECK(Accepts([](Config& c) { c.pressure_reference_ubar = c.pressure_max_ubar; }));
}

TEST_CASE("documented: a calibration needs a reading within 20 percent or 5 hPa of the standard") {
  CHECK(Calibrate(251.400, 209'500) == Error::Ok); // 209.5 hPa + 20 %
  CHECK(Calibrate(251.401, 209'500) == Error::OutOfRange);
  CHECK(Calibrate(167.600, 209'500) == Error::Ok);
  CHECK(Calibrate(167.599, 209'500) == Error::OutOfRange);
  CHECK(Calibrate(5.000, 0) == Error::Ok); // the whole window of a zero point
  CHECK(Calibrate(5.001, 0) == Error::OutOfRange);
  CHECK(Calibrate(-5.000, 0) == Error::Ok);
}

TEST_CASE("documented: readings at the plausibility limits are accepted, one step beyond not") {
  const Config c{};
  CHECK(Measure(c, [](fdo2_test::Scenario& s) { s.temperature_c = 70.0; }) == Error::Ok);
  CHECK(Measure(c, [](fdo2_test::Scenario& s) { s.temperature_c = 70.001; }) == Error::OutOfRange);
  CHECK(Measure(c, [](fdo2_test::Scenario& s) { s.temperature_c = -20.0; }) == Error::Ok);
  CHECK(Measure(c, [](fdo2_test::Scenario& s) { s.temperature_c = -20.001; }) == Error::OutOfRange);
  CHECK(Measure(c, [](fdo2_test::Scenario& s) { s.humidity_pct = 100.0; }) == Error::Ok);
  CHECK(Measure(c, [](fdo2_test::Scenario& s) { s.humidity_pct = 100.001; }) == Error::OutOfRange);
  CHECK(Measure(c, [](fdo2_test::Scenario& s) { s.humidity_pct = 0.0; }) == Error::Ok);
  CHECK(Measure(c, [](fdo2_test::Scenario& s) { s.humidity_pct = -0.001; }) == Error::OutOfRange);
  CHECK(Measure(c, [](fdo2_test::Scenario& s) { s.pressure_mbar = 0.0; }) == Error::Ok);
  CHECK(Measure(c, [](fdo2_test::Scenario& s) { s.pressure_mbar = -0.001; }) == Error::OutOfRange);
}

TEST_CASE("documented: a driver that was never started refuses every call and sends nothing") {
  fx::Rig r(fx::Permissive());
  std::array<int32_t, 2> words{};
  const std::array<int32_t, 1> one{1};
  CHECK(r.drv.MeasureOxygen().error == Error::NotInitialized);
  CHECK(r.drv.ReadUserMemory(0, words).error == Error::NotInitialized);
  CHECK(r.drv.WriteUserMemory(0, one).error == Error::NotInitialized);
  CHECK(r.drv.CalibrateZero(300).error == Error::NotInitialized);
  CHECK(r.drv.CalibrateAir(300).error == Error::NotInitialized);
  CHECK(r.drv.SetCrcEnabled(true).error == Error::NotInitialized);
  CHECK(r.drv.SetMeasurementMode(1).error == Error::NotInitialized);
  CHECK(r.drv.SetBroadcast(100).error == Error::NotInitialized);
  CHECK(r.drv.SetBaudRate(9600).error == Error::NotInitialized);
  CHECK_EQ(r.port.module.bytes_in, 0U);
}

TEST_CASE("documented: user memory spans of no words and of 65 words are refused unsent") {
  fx::Rig r(fx::Permissive());
  CHECK(r.Start() == Error::Ok);
  std::array<int32_t, 65> many{};
  const uint32_t before = r.port.module.bytes_in;
  CHECK(r.drv.ReadUserMemory(0, std::span<int32_t>{}).error == Error::InvalidArgument);
  CHECK(r.drv.ReadUserMemory(0, many).error == Error::InvalidArgument);
  CHECK(r.drv.WriteUserMemory(0, std::span<const int32_t>{}).error == Error::InvalidArgument);
  CHECK(r.drv.WriteUserMemory(0, many).error == Error::InvalidArgument);
  CHECK(r.drv.CalibrateAir(300, 0).error == Error::InvalidArgument);
  CHECK(r.drv.CalibrateAir(300, 1'000'001).error == Error::InvalidArgument);
  CHECK(r.drv.CalibrateAir(299).error == Error::InvalidArgument);
  CHECK_EQ(r.port.module.bytes_in, before);
}

TEST_CASE("documented: a broadcast probe window is 1 to 12000 ms") {
  fx::Rig r;
  CHECK(r.Start() == Error::Ok);
  CHECK(r.drv.ProbeBroadcast(0).error == Error::InvalidArgument);
  CHECK(r.drv.ProbeBroadcast(12'001).error == Error::InvalidArgument);
  CHECK(r.drv.ProbeBroadcast(1).ok());
  CHECK(r.drv.ProbeBroadcast(12'000).ok());
}
