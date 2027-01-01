// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Kokeb Labs
/**
 * @file test_session.cpp
 * @brief What a session forgets, what a refused call reports, and where each limit of the driver
 * is reached: the calibration window, the raw frame, stale lines and the listening window.
 */
#include <array>
#include <span>
#include <string>

#include "fixtures.hpp"

using fdo2::Error;
using fdo2::State;
using fdo2_test::FaultKind;

TEST_CASE("session: a new start-up forgets everything the last one read") {
  fx::Rig r(fx::Permissive());
  CHECK(r.Start() == Error::Ok);
  std::array<int32_t, 2> words{};
  CHECK(r.drv.MeasureOxygen().ok());
  CHECK(r.drv.MeasureRaw().ok());
  CHECK(r.drv.ReadVersion().ok());
  CHECK(r.drv.ReadUserMemory(0, words).ok());
  CHECK(r.drv.GetOxygen().ok());
  CHECK(r.drv.GetRaw().ok());
  CHECK(r.drv.GetUserMemory().ok());
  CHECK(r.drv.GetLastFrame().ok());
  CHECK(r.drv.Deinitialize().ok());
  CHECK(r.Start() == Error::Ok);
  CHECK(!r.drv.GetOxygen().ok());
  CHECK(!r.drv.GetRaw().ok());
  CHECK(!r.drv.GetUserMemory().ok());
  CHECK(!r.drv.GetLastFrame().ok());
  CHECK_EQ(r.drv.StreamSilentMs(), 0U);
}

TEST_CASE("session: before start-up a refused argument reports the state") {
  fx::Rig r(fx::Permissive());
  std::array<int32_t, 1> one{};
  CHECK(r.drv.ReadUserMemory(0, std::span<int32_t>{one}.first(0)).error == Error::NotInitialized);
  CHECK(r.drv.ReadUserMemory(0, one).error == Error::NotInitialized);
  CHECK(r.drv.StartSetBroadcast(100'000).error == Error::NotInitialized);
  CHECK(r.drv.StartSetBaudRate(1234).error == Error::NotInitialized);
  CHECK(r.drv.CalibrateAir(0).error == Error::NotInitialized);
  CHECK(r.drv.ProbeBroadcast(0).error == Error::NotInitialized);
}

TEST_CASE("session: while streaming a refused argument reports busy") {
  fdo2::Config c = fx::Permissive();
  c.crc = fdo2::CrcMode::Off;
  fx::Rig r(c);
  CHECK(r.Start() == Error::Ok);
  CHECK(r.drv.SetBroadcast(200).ok());
  std::array<int32_t, 1> one{};
  CHECK(r.drv.ReadUserMemory(0, std::span<int32_t>{one}.first(0)).error == Error::Busy);
  CHECK(r.drv.StartSetCrcEnabled(true).error == Error::Busy);
  CHECK(r.drv.StartSetBaudRate(1234).error == Error::Busy);
  CHECK(r.drv.CalibrateAir(0).error == Error::Busy);
  CHECK(r.drv.ProbeBroadcast(0).error == Error::Busy);
}

TEST_CASE("session: the stream silence is counted in milliseconds while streaming") {
  fx::Rig r(fx::Permissive());
  CHECK(r.Start() == Error::Ok);
  CHECK(r.drv.SetBroadcast(200).ok());
  r.port.module.SetPower(false);
  (void)r.drv.Poll();
  const uint32_t before = r.drv.StreamSilentMs();
  r.port.module.Elapse(5'000'000U);
  (void)r.drv.Poll();
  CHECK_EQ(r.drv.StreamSilentMs() - before, 5000U);
}

TEST_CASE("session: a listening window lasts as many milliseconds as asked") {
  fx::Rig r;
  CHECK(r.Start() == Error::Ok);
  const uint64_t before = r.port.module.now_us;
  const auto seen = r.drv.ProbeBroadcast(25);
  CHECK(seen.ok());
  CHECK(!seen.value);
  CHECK_EQ(r.port.module.now_us - before, 25'000U);
  CHECK(r.drv.ProbeBroadcast(0).error == Error::InvalidArgument);
  CHECK(r.drv.ProbeBroadcast(1).ok());
  CHECK(r.drv.ProbeBroadcast(fdo2::kBroadcastListenMsMax).ok());
  CHECK(r.drv.ProbeBroadcast(fdo2::kBroadcastListenMsMax + 1U).error == Error::InvalidArgument);
}

TEST_CASE("session: four stale lines are tolerated before the reply, a fifth is not") {
  for (const uint32_t stale : {fdo2::kMaxStale, fdo2::kMaxStale + 1U}) {
    fdo2::Config c{};
    c.retries = 0; // a retried read would hide the refusal
    fx::Rig r(c);
    CHECK(r.Start() == Error::Ok);
    CHECK(r.drv.StartMeasureOxygen().ok());
    const std::string other = "#VERS 8 1 357 15\r";
    std::string wire;
    for (uint32_t i = 0; i < stale; ++i) {
      wire += other;
    }
    r.port.module.Inject(wire);
    auto done = r.drv.Poll();
    for (int i = 0; i < 2000 && done.ok() && !done.value; ++i) {
      r.port.module.Elapse(1000U);
      done = r.drv.Poll();
    }
    if (stale == fdo2::kMaxStale) {
      CHECK(done.ok());
    } else {
      CHECK(done.error == Error::InvalidReply);
    }
    CHECK_EQ(r.drv.GetCounters().stale_lines, stale);
  }
}

TEST_CASE("session: a port may return exactly what it was asked for") {
  fx::Rig r;
  CHECK(r.Start() == Error::Ok);
  r.port.module.Inject(std::string(512, 'x'));
  CHECK(r.drv.Poll().ok());
  CHECK(r.drv.MeasureOxygen().ok());
}

TEST_CASE("session: a calibration is refused only outside its window") {
  // 20 % of the standard (209500 mhPa: 41900), and never less than the floor of 5000 mhPa.
  struct Case {
    uint8_t pct;
    double o2_hpa;
    bool accepted;
  };
  for (const Case k : {Case{20, 251.400, true}, Case{20, 251.401, false}, Case{20, 167.600, true},
                       Case{20, 167.599, false}, Case{1, 214.500, true}, Case{1, 214.501, false}}) {
    fdo2::Config c = fx::Permissive();
    c.cal_window_pct = k.pct;
    fx::Rig r(c);
    CHECK(r.Start() == Error::Ok);
    fx::WarmUp(r, k.o2_hpa);
    const auto done = r.drv.CalibrateHigh(209'500, 300);
    CHECK(done.ok() == k.accepted);
    CHECK(k.accepted || (done.error == Error::OutOfRange));
  }
}

TEST_CASE("session: a driver that was never started holds nothing") {
  fx::Rig r;
  CHECK(!r.drv.IsInitialized());
  CHECK(!r.drv.GetOxygen().ok());
  CHECK(!r.drv.GetRaw().ok());
  CHECK(!r.drv.GetVersion().ok());
  CHECK(!r.drv.GetUniqueId().ok());
  CHECK(!r.drv.GetUserMemory().ok());
  CHECK(!r.drv.GetLastFrame().ok());
  CHECK(!r.drv.CrcActive());
  CHECK(!r.drv.FlashWritePending());
  CHECK_EQ(r.drv.FlashWritesUsed(), 0U);
  CHECK_EQ(r.drv.DeviceErrorCode(), 0);
  CHECK_EQ(r.drv.StreamSilentMs(), 0U);
  CHECK_EQ(r.drv.GetIdentity().unique_id, 0U);
  const fdo2::Counters& c = r.drv.GetCounters();
  CHECK_EQ(c.transactions + c.retries + c.timeouts + c.crc_errors + c.invalid_replies +
               c.device_errors + c.stale_lines + c.broadcast_lines + c.flash_writes +
               c.bytes_discarded,
           0U);
  CHECK_EQ(r.port.module.commands.size(), 0U);
}

TEST_CASE("session: the numbers of the enumerations are stable") {
  CHECK_EQ(static_cast<int>(Error::NotReady), 25);
  CHECK_EQ(static_cast<int>(State::Uninitialized), 0);
  CHECK_EQ(static_cast<int>(fdo2::LogLevel::Error), 0);
  CHECK_EQ(static_cast<int>(fdo2::OperationKind::None), 0);
  CHECK_EQ(static_cast<int>(fdo2::Quality::Invalid), 3);
}

namespace {

/// A driver that streams, with the replies carrying a CRC.
struct Streaming {
  fx::Rig r;
  Streaming() : r(fx::Permissive()) {
    r.port.module.crc_on = true;
    CHECK(r.Start() == Error::Ok);
    CHECK(r.drv.SetBroadcast(200).ok());
  }
};

} // namespace

TEST_CASE("session: while streaming an interval out of range is an argument error") {
  Streaming s;
  CHECK(s.r.drv.StartSetBroadcast(0x10000U).error == Error::InvalidArgument);
}

TEST_CASE("session: a frame with a wrong CRC is reported and counted") {
  Streaming s;
  s.r.port.module.Inject("#MRAW 1 2 3 4 5 6 7 8: 1\r");
  CHECK(s.r.drv.Poll().error == Error::Crc);
  CHECK_EQ(s.r.drv.GetCounters().crc_errors, 1U);
}

TEST_CASE("session: a byte outside the grammar in the stream is counted") {
  Streaming s;
  s.r.port.module.Inject(std::string("\x01junk\r", 6));
  CHECK(s.r.drv.Poll().ok());
  CHECK_EQ(s.r.drv.GetCounters().invalid_replies, 1U);
}

TEST_CASE("session: a module that refuses a request no longer offers it") {
  fx::Rig r(fx::Permissive());
  CHECK(r.Start() == Error::Ok);
  CHECK(r.drv.GetIdentity().caps.broadcast);
  r.port.module.ArmWrite(FaultKind::ErrorCode, -26);
  CHECK(r.drv.SetBroadcast(200).error == Error::Unsupported);
  CHECK(!r.drv.GetIdentity().caps.broadcast);
}
