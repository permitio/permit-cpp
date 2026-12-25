#ifndef PERMIT_TESTS_SUPPORT_FOLDER_H
#define PERMIT_TESTS_SUPPORT_FOLDER_H

#include <filesystem>
#include <random>
#include <string>
#include <system_error>

namespace permit::test {

/// A new empty folder that is gone after the test. Two programs never get the same one.
class Folder {
 public:
  Folder() = default;
  Folder(const Folder&) = delete;
  Folder& operator=(const Folder&) = delete;
  // NOLINTNEXTLINE(bugprone-exception-escape): only a lack of memory throws.
  ~Folder() {
    std::error_code ignored;
    std::filesystem::remove_all(path_, ignored);
  }

  [[nodiscard]] const std::filesystem::path& path() const noexcept { return path_; }
  /// Returns the path of a file in this folder.
  [[nodiscard]] std::string file(const std::string& name) const { return (path_ / name).string(); }

 private:
  static std::filesystem::path make() {
    std::random_device random;
    while (true) {
      std::filesystem::path path =
          std::filesystem::temp_directory_path() / ("permit-test-" + std::to_string(random()));
      if (std::filesystem::create_directory(path)) return path;
    }
  }

  std::filesystem::path path_ = make();
};

}  // namespace permit::test

#endif  // PERMIT_TESTS_SUPPORT_FOLDER_H
