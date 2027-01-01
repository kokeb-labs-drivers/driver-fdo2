// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Kokeb Labs
/**
 * @file test_boundaries.cpp
 * @brief The edges of the protocol codec and of the configuration: the last value each rule
 * accepts and the first it refuses, and the numbers the data sheet gives, written out again.
 */
#include <array>
#include <bit>
#include <span>
#include <string>
#include <vector>

#include "fixtures.hpp"

using fdo2::Command;
using fdo2::Config;
using fdo2::Error;
using fdo2::ParseStatus;

namespace {

std::size_t Encode(Command c, const std::vector<int32_t>& args, std::span<char> out) {
  return fdo2::EncodeCommand(c, std::span<const int32_t>{args}, out);
}

fdo2::PushResult PushAll(fdo2::LineAssembler& a, const std::string& s) {
  fdo2::PushResult last = fdo2::PushResult::Pending;
  for (const char c : s) {
    last = a.PushByte(static_cast<uint8_t>(c));
  }
  return last;
}

bool Valid(const Config& c) {
  return fdo2::Validate(c) == Error::Ok;
}

template <typename T, typename V>
bool Accepts(T Config::* field, V value) {
  Config c{};
  c.*field = static_cast<T>(value);
  return Valid(c);
}

template <typename T>
bool Range(T Config::* field, int64_t low, int64_t high) {
  return Accepts(field, low) && Accepts(field, high) && !Accepts(field, low - 1) &&
         !Accepts(field, high + 1);
}

} // namespace

TEST_CASE("a command needs exactly its length of buffer") {
  std::array<char, 16> buf{};
  const std::span<char> all{buf};
  CHECK_EQ(Encode(Command::Vers, {}, all.first(6)), 6U);
  CHECK_EQ(Encode(Command::Vers, {}, all.first(5)), 0U);
  CHECK_EQ(Encode(Command::Crce, {1}, all.first(8)), 8U);
  CHECK_EQ(Encode(Command::Crce, {1}, all.first(7)), 0U);
  CHECK_EQ(Encode(Command::Crce, {1}, all.first(6)), 0U);
  CHECK_EQ(Encode(Command::Crce, {1}, all.first(5)), 0U);
  CHECK_EQ(Encode(Command::Cahi, {-12}, all.first(10)), 10U);
  CHECK_EQ(Encode(Command::Cahi, {-12}, all.first(9)), 0U);
  CHECK_EQ(Encode(Command::Cahi, {-12}, all.first(8)), 0U);
  CHECK_EQ(Encode(std::bit_cast<Command>(uint8_t{13}), {}, all), 0U);
}

TEST_CASE("every digit is written and read as itself") {
  std::array<char, 32> buf{};
  const std::size_t n = Encode(Command::Cahi, {1023456789}, buf);
  CHECK(std::string(buf.data(), n) == "#CAHI 1023456789\r");
  CHECK_EQ(fx::P("#CAHI 1023456789").values[0], 1023456789);
}

TEST_CASE("only the thirteen headers are known; any four capitals are a header") {
  const std::array<const char*, 13> names = {"VERS", "IDNR", "MOXY", "MRAW", "LOGO", "CRCE", "RDUM",
                                             "WRUM", "BAUD", "CALO", "CAHI", "BCST", "SETM"};
  for (std::size_t i = 0; i < names.size(); ++i) {
    const auto command = static_cast<Command>(i);
    CHECK(std::string(fdo2::HeaderOf(command)) == names[i]);
    const auto line = fx::P(std::string("#") + names[i]);
    CHECK(line.known);
    CHECK_EQ(line.command, command);
  }
  CHECK(std::string(fdo2::HeaderOf(std::bit_cast<Command>(uint8_t{13}))).empty());
  for (char letter = 'A'; letter <= 'Z'; ++letter) {
    const auto line = fx::P(std::string("#") + std::string(4, letter));
    CHECK_EQ(line.status, ParseStatus::Ok);
    CHECK(!line.known);
  }
}

TEST_CASE("the expected value count and reply bound of each command") {
  const std::array<int32_t, 2> args = {0, 3};
  const std::span<const int32_t> a{args};
  const std::array<std::size_t, 13> count = {4, 1, 3, 8, 0, 1, 5, 5, 1, 0, 1, 1, 1};
  const std::array<uint32_t, 13> chars = {48, 40, 56, 120, 40, 40, 68, 68, 40, 40, 40, 40, 40};
  for (std::size_t i = 0; i < count.size(); ++i) {
    const auto command = static_cast<Command>(i);
    CHECK_EQ(fdo2::ExpectedCount(command, a), count[i]);
    CHECK_EQ(fdo2::MaxReplyChars(command, 3), chars[i]);
  }
  CHECK_EQ(fdo2::ExpectedCount(Command::Rdum, a.first(1)), 0U);
}

TEST_CASE("a line takes 0x20 to 0x7E and at most 799 characters") {
  for (const int byte : {0x20, 0x7E}) {
    fdo2::LineAssembler a;
    CHECK(a.PushByte(static_cast<uint8_t>(byte)) == fdo2::PushResult::Pending);
    CHECK_EQ(a.Pending(), 1U);
  }
  for (const int byte : {0x1F, 0x7F}) {
    fdo2::LineAssembler a;
    CHECK(PushAll(a, "ab") == fdo2::PushResult::Pending);
    CHECK(a.PushByte(static_cast<uint8_t>(byte)) == fdo2::PushResult::Bad);
    CHECK(a.Discarding());
    CHECK_EQ(a.Pending(), 0U);
    CHECK_EQ(a.TakeDiscarded(), 3U);
    CHECK_EQ(a.TakeDiscarded(), 0U);
  }
  fdo2::LineAssembler a;
  CHECK(PushAll(a, std::string(799, 'x')) == fdo2::PushResult::Pending);
  CHECK(a.PushByte('\r') == fdo2::PushResult::Line);
  CHECK_EQ(a.Line().size(), 799U);
  CHECK(PushAll(a, std::string(800, 'x')) == fdo2::PushResult::Bad);
  CHECK_EQ(a.TakeDiscarded(), 800U);
}

TEST_CASE("a CRC suffix is a colon, one space and a 16 bit number") {
  const auto status = [](const std::string& s) { return fx::P(s).status; };
  CHECK_EQ(status("#LOGO:"), ParseStatus::Malformed);
  CHECK_EQ(status("#LOGO: "), ParseStatus::Malformed);
  CHECK_EQ(status("#LOGO:12"), ParseStatus::Malformed);
  CHECK_EQ(status("#LOGO: 000001"), ParseStatus::Malformed);
  CHECK_EQ(status("#LOGO: 65536"), ParseStatus::Malformed);
  CHECK_EQ(status("#LOGO: -1"), ParseStatus::Malformed);
  CHECK_EQ(status(fx::WithCrc("#LOGO")), ParseStatus::Ok);
  CHECK(fx::P(fx::WithCrc("#LOGO")).crc_present);
  // An error code is one negative number.
  CHECK_EQ(fx::P("#ERRO -2147483648").error_code, INT32_MIN);
  CHECK_EQ(fx::P("#ERRO -2147483648").status, ParseStatus::Ok);
  CHECK_EQ(fx::P("#ERRO 0").status, ParseStatus::Malformed);
  CHECK_EQ(fx::P("#ERRO").status, ParseStatus::Malformed);
  CHECK_EQ(fx::P("#ERRO -1 -2").count, 0U);
}

TEST_CASE("the volume percent rounds half away from zero and stays in 32 bits") {
  CHECK_EQ(fdo2::VolumePercentMilli(1, 200'000).value, 1);
  CHECK_EQ(fdo2::VolumePercentMilli(-1, 200'000).value, -1);
  CHECK_EQ(fdo2::VolumePercentMilli(1, 200'001).value, 0);
  CHECK_EQ(fdo2::VolumePercentMilli(203'456, 1'000'000).value, 20'346);
  CHECK_EQ(fdo2::VolumePercentMilli(INT32_MAX, 100'000).value, INT32_MAX);
  CHECK_EQ(fdo2::VolumePercentMilli(INT32_MIN, 100'000).value, INT32_MIN);
  CHECK(fdo2::VolumePercentMilli(INT32_MAX, 99'999).error == Error::OutOfRange);
  CHECK(fdo2::VolumePercentMilli(INT32_MIN, 99'999).error == Error::OutOfRange);
  CHECK(fdo2::VolumePercentMilli(1, 0).error == Error::InvalidArgument);
}

TEST_CASE("the airtime rounds up, is 0 without a rate and saturates") {
  CHECK_EQ(fdo2::AirtimeUs(1, 0), 0U);
  CHECK_EQ(fdo2::AirtimeUs(1, 19'200), 521U);
  CHECK_EQ(fdo2::AirtimeUs(1, 10), 1'000'000U);
  CHECK_EQ(fdo2::AirtimeUs(429'496, 1000), 4'294'960'000U);
  CHECK_EQ(fdo2::AirtimeUs(429'497, 1000), 0xFFFF'FFFFU);
}

TEST_CASE("each Config field is accepted from its first to its last value") {
  CHECK(Range(&Config::power_up_ms, 1000, 30'000));
  CHECK(Range(&Config::command_ms, 10, 5000));
  CHECK(Range(&Config::measurement_ms, 50, 5000));
  CHECK(Range(&Config::calibration_ms, 10'000, 60'000));
  CHECK(Range(&Config::flash_ms, 100, 30'000));
  CHECK(Range(&Config::logo_ms, 100, 10'000));
  CHECK(Range(&Config::power_off_ms, 10, 10'000));
  CHECK(Accepts(&Config::margin_ms, 1000) && !Accepts(&Config::margin_ms, 1001));
  CHECK(Accepts(&Config::retries, 3) && !Accepts(&Config::retries, 4));
  CHECK(Accepts(&Config::broadcast_listen_ms, 12'000));
  CHECK(!Accepts(&Config::broadcast_listen_ms, 12'001));
  CHECK(Range(&Config::max_flash_writes, 1, 64));
  CHECK(Accepts(&Config::min_steady_s, 3600) && !Accepts(&Config::min_steady_s, 3601));
  CHECK(Range(&Config::cal_window_pct, 1, 100));
  CHECK(Range(&Config::cal_window_min_mhpa, 1000, 50'000));
}

TEST_CASE("the plausibility windows are ordered and hold the reference pressure") {
  CHECK(Accepts(&Config::o2_min_mhpa, 0) && !Accepts(&Config::o2_min_mhpa, 1));
  Config c{};
  c.o2_max_mhpa = c.o2_min_mhpa;
  CHECK(!Valid(c));
  c.o2_max_mhpa = c.o2_min_mhpa + 1;
  CHECK(Valid(c));
  c = Config{};
  c.temp_max_mc = c.temp_min_mc;
  CHECK(!Valid(c));
  c.temp_max_mc = c.temp_min_mc + 1;
  CHECK(Valid(c));
  c = Config{};
  c.pressure_max_ubar = c.pressure_min_ubar;
  CHECK(!Valid(c));
  c.pressure_max_ubar = c.pressure_min_ubar + 1;
  CHECK(Valid(c));
  c = Config{};
  c.pressure_min_ubar = 1;
  CHECK(Valid(c));
  c.pressure_min_ubar = 0;
  CHECK(!Valid(c));
  CHECK(Accepts(&Config::humidity_max_mpct, 1) && !Accepts(&Config::humidity_max_mpct, 0));
  CHECK(Accepts(&Config::pressure_reference_ubar, 250'000));
  CHECK(Accepts(&Config::pressure_reference_ubar, 1'200'000));
  CHECK(!Accepts(&Config::pressure_reference_ubar, 249'999));
  CHECK(!Accepts(&Config::pressure_reference_ubar, 1'200'001));
}

TEST_CASE("the defaults are the documented values") {
  const Config c{};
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
  CHECK(c.strict_spacing && c.ignore_lf && c.erro_without_crc);
  CHECK_EQ(c.broadcast_listen_ms, 0U);
  CHECK(!c.allow_persistent_writes);
  CHECK_EQ(c.max_flash_writes, 8U);
  CHECK_EQ(c.min_steady_s, 300U);
  CHECK_EQ(c.o2_min_mhpa, -5000);
  CHECK_EQ(c.o2_max_mhpa, 2'100'000);
  CHECK_EQ(c.temp_min_mc, -20'000);
  CHECK_EQ(c.temp_max_mc, 70'000);
  CHECK_EQ(c.pressure_min_ubar, 250'000);
  CHECK_EQ(c.pressure_max_ubar, 1'200'000);
  CHECK_EQ(c.humidity_max_mpct, 100'000);
  CHECK_EQ(c.pressure_reference_ubar, 0);
  CHECK_EQ(c.cal_window_pct, 20U);
  CHECK_EQ(c.cal_window_min_mhpa, 5000);
}

TEST_CASE("an empty result, reading or line holds nothing") {
  const fdo2::Oxygen o{};
  CHECK(o.o2_mhpa == 0 && o.temperature_mc == 0 && o.status.word == 0U && !o.warming_up);
  const fdo2::Raw r{};
  CHECK(r.dphi_mdeg == 0 && r.signal_uv == 0 && r.ambient_uv == 0 && r.pressure_ubar == 0 &&
        r.humidity_mpct == 0);
  const fdo2::Version v{};
  CHECK(v.device_id == 0 && v.channels == 0 && v.firmware == 0 && v.sensors == 0);
  const fdo2::Capabilities k{};
  CHECK(!k.user_memory && !k.broadcast && !k.crc_persistent && !k.calibration_error &&
        !k.set_mode && !k.status_bit0 && !k.temp_flag_reliable);
  const fdo2::Identity i{};
  CHECK(i.unique_id == 0U && !i.noise_erratum);
  const fdo2::Counters n{};
  CHECK(n.transactions == 0U && n.retries == 0U && n.timeouts == 0U && n.crc_errors == 0U &&
        n.invalid_replies == 0U && n.device_errors == 0U && n.stale_lines == 0U &&
        n.broadcast_lines == 0U && n.flash_writes == 0U && n.bytes_discarded == 0U);
  const fdo2::ParsedLine p{};
  CHECK(!p.known && !p.erro && !p.crc_present && p.count == 0U && p.error_code == 0 && p.big == 0U);
  const fdo2::ParseOptions q{};
  CHECK(!q.crc_required && !q.crc_forbidden && q.strict_spacing && q.erro_without_crc);
}

TEST_CASE("the electrical and timing requirements are the data sheet's") {
  CHECK_EQ(fdo2::kPortDefaultBaud, 19'200U);
  CHECK_EQ(fdo2::kLogicLevelMv, 3000U);
  CHECK_EQ(fdo2::kMaxLogicLevelMv, 3300U);
  CHECK_EQ(fdo2::kSupplyMinMv, 3300U);
  CHECK_EQ(fdo2::kSupplyMaxMv, 5000U);
  CHECK_EQ(fdo2::kPowerUpMs, 1000U);
  CHECK_EQ(fdo2::kRxBufferBytes, 800U);
  CHECK_EQ(fdo2::kTurnaroundUs, 2000U);
  CHECK_EQ(fdo2::kMaxBaudRate, 115'200U);
  CHECK_EQ(fdo2::kWarmUpSeconds, 180U);
  CHECK_EQ(fdo2::kMaxStale, 4U);
  CHECK_EQ(fdo2::kMaxLineLength, 800U);
  CHECK_EQ(fdo2::kMaxCommandLength, 800U);
}

TEST_CASE("a user memory range ends at word 63") {
  std::array<char, 64> buf{};
  CHECK(Encode(Command::Rdum, {0, 64}, buf) != 0U);
  CHECK(Encode(Command::Rdum, {63, 1}, buf) != 0U);
  CHECK_EQ(Encode(Command::Rdum, {63, 2}, buf), 0U);
  CHECK_EQ(Encode(Command::Rdum, {1, 64}, buf), 0U);
  CHECK_EQ(Encode(Command::Rdum, {64, 1}, buf), 0U);
  CHECK_EQ(Encode(Command::Rdum, {0, 65}, buf), 0U);
  CHECK_EQ(Encode(Command::Rdum, {0, 0}, buf), 0U);
}

TEST_CASE("a CRC suffix is a space and at most five digits up to 65535") {
  CHECK_EQ(fx::P("#LOGO: 000001").status, ParseStatus::Malformed);
  CHECK_EQ(fx::P("#LOGO: 65536").status, ParseStatus::Malformed);
  CHECK_EQ(fx::P("#LOGO: -1").status, ParseStatus::Malformed);
  CHECK_EQ(fx::P("#LOGO:12").status, ParseStatus::Malformed);
  CHECK_EQ(fx::P("#LOGO: ").status, ParseStatus::Malformed);
  CHECK_EQ(fx::P("#LOGO:").status, ParseStatus::Malformed);
}
