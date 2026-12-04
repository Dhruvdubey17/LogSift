// MappedFile: takes a path and gives back the file's bytes, mapped read-only into memory, so a
// multi-gigabyte log is never copied. The map is removed in the destructor.
// Throws when the file can't be opened or mapped, with the path in the message.
#pragma once

#include <cstddef>
#include <string>
#include <string_view>

class MappedFile {
 public:
  explicit MappedFile(const std::string& path);
  ~MappedFile();

  MappedFile(const MappedFile&) = delete;
  MappedFile& operator=(const MappedFile&) = delete;

  [[nodiscard]] std::string_view bytes() const;

 private:
  void* map_ = nullptr;  // stays null for an empty file, which has nothing to map
  std::size_t size_ = 0;
};
