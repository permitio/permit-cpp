#ifndef PERMIT_PAGE_H
#define PERMIT_PAGE_H

#include <climits>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace permit {

/// Which page of a list to read.
struct ListOptions {
  /// The first page is 1.
  int page = 1;
  /// The number of items on a page. If it is not set, the API decides, or `all` takes the most.
  std::optional<int> per_page{};
};

/// One page of a list.
template <class T>
struct Page {
  /// The items of this page.
  std::vector<T> items;
  /// The number of items on all pages, if the API gives it.
  std::optional<std::int64_t> total_count{};
  /// The number of pages, if the API gives it.
  std::optional<std::int64_t> page_count{};
};

/// Every item of a list. It reads the next page when a loop needs it, so each step can throw.
///
///     for (const permit::UserRead& user : client.users().all()) {
///       std::cout << user.key << '\n';
///     }
///
/// Each page is a call of its own, with the whole time limit of the client. Each begin() reads the
/// list from the start.
template <class T>
class Paged {
 public:
  /// Stands on one item. A copy shares the place in the list, so use only one of them.
  class iterator {
   public:
    /// It reads the list once, from the start to the end.
    using iterator_category = std::input_iterator_tag;
    /// The type of an item.
    using value_type = T;
    /// Not used, but the standard library asks for it.
    using difference_type = std::ptrdiff_t;
    /// What `->` returns.
    using pointer = const T*;
    /// What `*` returns.
    using reference = const T&;

    /// Creates the end of every list.
    iterator() = default;

    /// Returns the item. It is valid until the next `++`.
    reference operator*() const { return state_->items[state_->index]; }
    /// Returns the item. It is valid until the next `++`.
    pointer operator->() const { return &**this; }
    /// If it throws, the iterator still stands on the same item, and the next `++` asks for the
    /// same page again.
    iterator& operator++() {
      if (state_->index + 1 < state_->items.size()) {
        ++state_->index;
      } else {
        load();
      }
      return *this;
    }
    /// Does the same, and returns nothing.
    void operator++(int) { ++*this; }

    /// Two iterators are equal only at the end.
    friend bool operator==(const iterator& left, const iterator& right) {
      return left.state_ == right.state_;
    }
    friend bool operator!=(const iterator& left, const iterator& right) { return !(left == right); }

   private:
    friend class Paged;
    struct State {
      std::function<Page<T>(int)> read;
      // Wider than a page number, so that it can count past the largest one.
      std::int64_t next_page = 1;
      std::vector<T> items{};
      std::size_t index = 0;
      int repeated = 0;
    };
    explicit iterator(std::shared_ptr<State> state) : state_(std::move(state)) { load(); }

    void load() {
      // A route that ignores the page number gives the same page forever. One repeated page can
      // also mean that new items moved a page back, so only the second one ends the list.
      while (state_->repeated < 2 && state_->next_page <= INT_MAX) {
        std::vector<T> items = state_->read(static_cast<int>(state_->next_page)).items;
        ++state_->next_page;
        if (items.empty()) break;
        if (items == state_->items) {
          ++state_->repeated;
          continue;
        }
        state_->items = std::move(items);
        state_->index = 0;
        state_->repeated = 0;
        return;
      }
      state_.reset();
    }

    std::shared_ptr<State> state_;
  };
  /// The items can't be changed.
  using const_iterator = iterator;

  /// For the services of the SDK. `read` returns the page with the given number.
  Paged(std::function<Page<T>(int)> read, int first_page)
      : read_(std::move(read)), first_page_(first_page) {}

  /// Reads the first page.
  [[nodiscard]] iterator begin() const {
    return iterator(
        std::make_shared<typename iterator::State>(typename iterator::State{read_, first_page_}));
  }
  /// Returns the end. It sends nothing.
  [[nodiscard]] iterator end() const { return iterator(); }

 private:
  std::function<Page<T>(int)> read_;
  int first_page_;
};

}  // namespace permit

#endif  // PERMIT_PAGE_H
