#include <permit/page.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <permit/errors.h>
#include <algorithm>
#include <cstddef>
#include <limits>
#include <optional>
#include <string>
#include <vector>

namespace permit::test {
namespace {

using testing::ElementsAre;
using testing::IsEmpty;
using Items = std::vector<std::string>;

/// A list whose pages are given. Every page after them is empty.
struct Source {
  std::vector<Items> pages;
  /// The number of the request that throws. 0 is none.
  std::size_t fails_at = 0;
  /// The pages that were asked for.
  std::vector<int> asked{};

  Paged<std::string> list(int first_page = 1) {
    return {[this](int page) -> Page<std::string> {
              asked.push_back(page);
              if (fails_at == asked.size()) throw ConnectionError("list_users", "lost");
              const auto index = static_cast<std::size_t>(page - 1);
              return {index < pages.size() ? pages[index] : Items()};
            },
            first_page};
  }
};

Items read(const Paged<std::string>& list) { return {list.begin(), list.end()}; }

TEST(PagedTest, ReadsPastAShortPageToTheFirstEmptyOne) {
  Source source{{{"a", "b"}, {"c"}, {"d"}, {}, {"e"}}};
  EXPECT_THAT(read(source.list()), ElementsAre("a", "b", "c", "d"));
  EXPECT_THAT(source.asked, ElementsAre(1, 2, 3, 4));
}

TEST(PagedTest, AnEmptyListIsOneRequest) {
  Source source{{}};
  EXPECT_THAT(read(source.list()), IsEmpty());
  EXPECT_THAT(source.asked, ElementsAre(1));
}

TEST(PagedTest, StartsAtTheGivenPage) {
  Source source{{{"a"}, {"b"}, {"c"}}};
  EXPECT_THAT(read(source.list(2)), ElementsAre("b", "c"));
  EXPECT_THAT(source.asked, ElementsAre(2, 3, 4));
}

TEST(PagedTest, ReadsAPageOnlyWhenItIsNeeded) {
  Source source{{{"a", "b"}, {"c"}}};
  const Paged<std::string> list = source.list();
  EXPECT_THAT(source.asked, IsEmpty());
  auto item = list.begin();
  ++item;
  EXPECT_EQ(*item, "b");
  EXPECT_EQ(item->size(), 1U);
  EXPECT_THAT(source.asked, ElementsAre(1));
}

TEST(PagedTest, EachBeginStartsAgain) {
  Source source{{{"a"}}};
  const Paged<std::string> list = source.list();
  EXPECT_THAT(read(list), ElementsAre("a"));
  EXPECT_THAT(read(list), ElementsAre("a"));
  EXPECT_THAT(source.asked, ElementsAre(1, 2, 1, 2));
}

TEST(PagedTest, SkipsOnePageThatRepeatsTheLastOne) {
  Source source{{{"a"}, {"a"}, {"b"}, {"b"}, {"c"}}};
  EXPECT_THAT(read(source.list()), ElementsAre("a", "b", "c"));
}

TEST(PagedTest, EndsWhenAPageRepeatsTwice) {
  Source source{{{"a", "b"}, {"a", "b"}, {"a", "b"}, {"c"}}};
  EXPECT_THAT(read(source.list()), ElementsAre("a", "b"));
  EXPECT_THAT(source.asked, ElementsAre(1, 2, 3));
}

TEST(PagedTest, EndsAfterTheLargestPageNumber) {
  constexpr int largest = std::numeric_limits<int>::max();
  Source empty{{}};
  EXPECT_THAT(read(empty.list(largest)), IsEmpty());
  EXPECT_THAT(empty.asked, ElementsAre(largest));

  std::vector<int> asked;
  const Paged<std::string> same_on_each_page(
      [&asked](int page) -> Page<std::string> {
        asked.push_back(page);
        return {{"a"}};
      },
      largest);
  EXPECT_THAT(read(same_on_each_page), ElementsAre("a"));
  EXPECT_THAT(asked, ElementsAre(largest));
}

TEST(PagedTest, AsksForTheSamePageAgainAfterAnError) {
  Source source{{{"a", "b"}, {"c"}}, 2};
  const Paged<std::string> list = source.list();
  auto item = list.begin();
  ++item;
  EXPECT_THROW(++item, ConnectionError);
  ASSERT_NE(item, list.end());
  EXPECT_EQ(*item, "b") << "the iterator still stands on the last item";
  ++item;
  EXPECT_EQ(*item, "c");
  ++item;
  EXPECT_EQ(item, list.end());
  EXPECT_THAT(source.asked, ElementsAre(1, 2, 2, 3));
}

TEST(PagedTest, AnErrorAfterARepeatedPageLosesNothing) {
  Source source{{{"a"}, {"a"}, {"b"}}, 3};
  auto item = source.list().begin();
  EXPECT_THROW(++item, ConnectionError);
  EXPECT_EQ(*item, "a");
  ++item;
  EXPECT_EQ(*item, "b");
  EXPECT_THAT(source.asked, ElementsAre(1, 2, 3, 3));
}

TEST(PagedTest, AnErrorOfTheFirstPageComesFromBegin) {
  Source source{{{"a"}}, 1};
  const Paged<std::string> list = source.list();
  EXPECT_THROW(static_cast<void>(list.begin()), ConnectionError);
  EXPECT_THAT(read(list), ElementsAre("a"));
}

TEST(PagedTest, WorksWithTheStandardAlgorithms) {
  Source source{{{"a", "b"}, {"c"}}};
  const Paged<std::string> list = source.list();
  EXPECT_EQ(std::count_if(list.begin(), list.end(), [](const auto& item) { return item > "a"; }),
            2);
  EXPECT_EQ(*std::find(list.begin(), list.end(), "c"), "c");
}

TEST(PageTest, HasNoCountsUnlessTheApiGivesThem) {
  const Page<int> page{{1, 2}};
  EXPECT_THAT(page.items, ElementsAre(1, 2));
  EXPECT_EQ(page.total_count, std::nullopt);
  EXPECT_EQ(page.page_count, std::nullopt);
  EXPECT_EQ(ListOptions().page, 1);
  EXPECT_EQ(ListOptions().per_page, std::nullopt);
}

}  // namespace
}  // namespace permit::test
