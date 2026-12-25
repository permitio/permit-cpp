#include <permit/timestamp.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <chrono>
#include <stdexcept>
#include <string>

#include "json/codec.h"

namespace permit::test {
namespace {

using detail::Codec;
using detail::InvalidReply;
using detail::Where;
using std::chrono::microseconds;
using testing::ThrowsMessage;

Timestamp read(const std::string& text) {
  return Codec<Timestamp>::read(text, Where{"Thing", "created_at"});
}
std::string write(std::int64_t since_1970) {
  return Codec<Timestamp>::write(Timestamp(microseconds(since_1970))).as_string();
}
std::int64_t since_1970(const std::string& text) { return read(text).time_since_epoch().count(); }

TEST(TimestampTest, ReadsATimeInUtc) {
  EXPECT_EQ(since_1970("1970-01-01T00:00:00Z"), 0);
  EXPECT_EQ(since_1970("2026-01-02T03:04:05Z"), 1'767'323'045'000'000);
  EXPECT_EQ(since_1970("2026-01-02t03:04:05z"), 1'767'323'045'000'000);
  EXPECT_EQ(since_1970("2026-01-02T03:04:05"), 1'767'323'045'000'000) << "without a zone";
}

TEST(TimestampTest, ReadsAnOffset) {
  EXPECT_EQ(read("2026-01-02T05:04:05+02:00"), read("2026-01-02T03:04:05Z"));
  EXPECT_EQ(read("2026-01-01T21:34:05-05:30"), read("2026-01-02T03:04:05Z"));
  EXPECT_EQ(read("2026-01-02T03:04:05+00:00"), read("2026-01-02T03:04:05Z"));
}

TEST(TimestampTest, CutsAFractionAfterSixDigits) {
  EXPECT_EQ(since_1970("1970-01-01T00:00:00.5Z"), 500'000);
  EXPECT_EQ(since_1970("1970-01-01T00:00:00.123456Z"), 123'456);
  EXPECT_EQ(since_1970("1970-01-01T00:00:00.123456999+00:00"), 123'456);
  EXPECT_EQ(since_1970("1969-12-31T23:59:59.999999Z"), -1);
}

TEST(TimestampTest, KnowsTheLengthOfEachMonth) {
  EXPECT_EQ(read("2024-02-29T00:00:00Z") + std::chrono::hours(24), read("2024-03-01T00:00:00Z"));
  EXPECT_EQ(read("2000-02-29T00:00:00Z") + std::chrono::hours(24), read("2000-03-01T00:00:00Z"));
  EXPECT_EQ(read("2025-12-31T00:00:00Z") + std::chrono::hours(24), read("2026-01-01T00:00:00Z"));
  EXPECT_EQ(read("1900-02-28T00:00:00Z") + std::chrono::hours(24), read("1900-03-01T00:00:00Z"));
}

TEST(TimestampTest, RefusesWhatIsNoTime) {
  for (const char* text : {"",
                           "yesterday",
                           "2026-01-02",
                           "2026-01-02T03:04",
                           "2026-01-02 03:04:05Z",
                           "2026-1-2T03:04:05Z",
                           "2026-13-01T00:00:00Z",
                           "2026-00-01T00:00:00Z",
                           "2026-02-29T00:00:00Z",
                           "1900-02-29T00:00:00Z",
                           "2026-01-00T00:00:00Z",
                           "2026-01-32T00:00:00Z",
                           "2026-01-02T24:00:00Z",
                           "2026-01-02T03:60:00Z",
                           "2026-01-02T03:04:60Z",
                           "2026-01-02T03:04:05.Z",
                           "2026-01-02T03:04:05,5Z",
                           "2026-01-02T03:04:05+0200",
                           "2026-01-02T03:04:05+24:00",
                           "2026-01-02T03:04:05+02:60",
                           "2026-01-02T03:04:05ZZ",
                           "2026-01-02T03:04:05 Z",
                           "-026-01-02T03:04:05Z",
                           "2026-01-02T03:04:+5Z",
                           "2026-01-02T03:04:05+02:00 "}) {
    EXPECT_THAT([&] { static_cast<void>(read(text)); },
                ThrowsMessage<InvalidReply>("Thing.created_at must be a date and time"))
        << text;
  }
  EXPECT_THAT([] { static_cast<void>(Codec<Timestamp>::read(Json(1), Where{"Thing", "at"})); },
              ThrowsMessage<InvalidReply>("Thing.at must be a date and time"));
}

TEST(TimestampTest, WritesUtcWithTheFractionThatIsThere) {
  EXPECT_EQ(write(0), "1970-01-01T00:00:00Z");
  EXPECT_EQ(write(1'767'323'045'000'000), "2026-01-02T03:04:05Z");
  EXPECT_EQ(write(1'767'323'045'000'100), "2026-01-02T03:04:05.000100Z");
  EXPECT_EQ(write(-1), "1969-12-31T23:59:59.999999Z");
}

TEST(TimestampTest, WhatIsWrittenCanBeRead) {
  for (const char* text :
       {"0000-01-01T00:00:00Z", "0000-02-29T23:59:59.000001Z", "1582-10-15T12:00:00Z",
        "2024-02-29T00:00:00Z", "2100-02-28T23:59:59Z", "9999-12-31T23:59:59.999999Z"}) {
    EXPECT_EQ(Codec<Timestamp>::write(read(text)).as_string(), text);
  }
}

TEST(TimestampTest, RefusesAYearWithoutFourDigits) {
  const auto writing = [](Timestamp time) {
    return [time] { static_cast<void>(Codec<Timestamp>::write(time)); };
  };
  const auto problem =
      ThrowsMessage<std::invalid_argument>("a time is outside of the years 0 to 9999");
  EXPECT_THAT(writing(read("9999-12-31T23:59:59.999999Z") + microseconds(1)), problem);
  EXPECT_THAT(writing(read("0000-01-01T00:00:00Z") - microseconds(1)), problem);
  EXPECT_THAT(writing((Timestamp::max)()), problem);
  EXPECT_THAT(writing((Timestamp::min)()), problem);
}

}  // namespace
}  // namespace permit::test
