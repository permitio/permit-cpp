#include "json/text.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <stdexcept>
#include <string>

namespace permit::test {
namespace {

using detail::is_blank;
using detail::is_one_word;
using detail::is_valid_utf8;
using detail::one_line;
using detail::require_text;
using testing::ThrowsMessage;

TEST(TextTest, KnowsValidUtf8) {
  for (const std::string& text :
       {std::string(), std::string("a\0b", 3), std::string("\x7F"), std::string("\xC2\x80"),
        std::string("\xDF\xBF"), std::string("\xE0\xA0\x80"), std::string("\xED\x9F\xBF"),
        std::string("\xEE\x80\x80"), std::string("\xEF\xBF\xBF"), std::string("\xF0\x90\x80\x80"),
        std::string("\xF4\x8F\xBF\xBF")}) {
    EXPECT_TRUE(is_valid_utf8(text)) << testing::PrintToString(text);
  }
  for (const char* text :
       {"\x80", "\xBF", "\xC0\xAF", "\xC1\xBF", "\xC3", "a\xC3", "\xC3(", "\xE0\x9F\xBF",
        "\xE2\x82", "\xE2\x82(", "\xED\xA0\x80", "\xED\xBF\xBF", "\xF0\x8F\xBF\xBF", "\xF0\x9F\x98",
        "\xF0\x9F\x98(", "\xF4\x90\x80\x80", "\xF5\x80\x80\x80", "\xFF"}) {
    EXPECT_FALSE(is_valid_utf8(text)) << testing::PrintToString(text);
  }
}

TEST(TextTest, KnowsBlankText) {
  for (const std::string& text :
       {std::string(), std::string(" "), std::string("\t\r\n"), std::string("\0\x1F\x7F", 3),
        std::string("\xC2\x85"), std::string("\xC2\xA0"), std::string("\xE1\x9A\x80"),
        std::string("\xE2\x80\x80"), std::string("\xE2\x80\x8A"), std::string("\xE2\x80\xA8"),
        std::string("\xE2\x80\xA9"), std::string("\xE2\x80\xAF"), std::string("\xE2\x81\x9F"),
        std::string("\xE3\x80\x80 ")}) {
    EXPECT_TRUE(is_blank(text)) << testing::PrintToString(text);
  }
  for (const char* text : {"a", " a ", "\xC3\xA9", "\xE2\x80\x8B", "\xC2\x84", "\xFF", " \xC2"}) {
    EXPECT_FALSE(is_blank(text)) << testing::PrintToString(text);
  }
}

TEST(TextTest, KnowsOneWordForAHeader) {
  for (const char* text : {"a", "!~", "permit_key_a-b.c"}) EXPECT_TRUE(is_one_word(text)) << text;
  for (const std::string& text :
       {std::string(), std::string(" "), std::string("a b"), std::string("a\n"),
        std::string("a\0", 2), std::string("\x7F"), std::string("\xC3\xA9")}) {
    EXPECT_FALSE(is_one_word(text)) << testing::PrintToString(text);
  }
}

TEST(TextTest, RequireTextNamesTheOperationAndTheParameter) {
  EXPECT_NO_THROW(require_text("check", "action", "read"));
  EXPECT_THAT([] { require_text("check", "action", " \n"); },
              ThrowsMessage<std::invalid_argument>("check: action is blank"));
  EXPECT_THAT([] { require_text("check", "action", "private\xFF"); },
              ThrowsMessage<std::invalid_argument>("check: action is not valid UTF-8"));
}

TEST(TextTest, OneLineHasNoControlCharacters) {
  EXPECT_EQ(one_line("a b\xC3\xA9\xF0\x9F\x98\x80"), "a b\xC3\xA9\xF0\x9F\x98\x80");
  EXPECT_EQ(one_line("a\r\n\tb\x1B[31m\x7F"), "a b [31m ");
  EXPECT_EQ(one_line(std::string("a\0b", 3)), "a b");
  EXPECT_EQ(one_line("a\xC2\x9B\xE2\x80\xA8\xE2\x80\xA9z"), "a z");
  EXPECT_EQ(one_line(""), "");
}

TEST(TextTest, OneLineIsValidUtf8) {
  EXPECT_EQ(one_line("a\xFF\xC3(\xE2\x82"), "a\xEF\xBF\xBD\xEF\xBF\xBD(\xEF\xBF\xBD\xEF\xBF\xBD");
}

}  // namespace
}  // namespace permit::test
