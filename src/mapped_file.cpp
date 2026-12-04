#include "mapped_file.h"

#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cerrno>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>

using namespace std;

namespace {

// Closes the descriptor when it goes out of scope, so the constructor below can throw anywhere.
class FileDescriptor {
 public:
  explicit FileDescriptor(int fd) : fd_(fd) {}
  ~FileDescriptor() {
    if (fd_ >= 0) {
      close(fd_);
    }
  }

  FileDescriptor(const FileDescriptor&) = delete;
  FileDescriptor& operator=(const FileDescriptor&) = delete;

  [[nodiscard]] int get() const { return fd_; }

 private:
  int fd_;
};

// The message reads "can't open <path>: No such file or directory".
[[noreturn]] void fail(const string& what, const string& path) {
  throw system_error(errno, generic_category(), what + " " + path);
}

}  // namespace

// The map stays valid after the descriptor closes, so the descriptor only lives in here.
MappedFile::MappedFile(const string& path) {
  const FileDescriptor file(open(path.c_str(), O_RDONLY | O_CLOEXEC));
  if (file.get() < 0) {
    fail("can't open", path);
  }
  struct stat info{};
  if (fstat(file.get(), &info) != 0) {
    fail("can't read", path);
  }
  if (S_ISDIR(info.st_mode)) {
    throw runtime_error(path + " is a directory");
  }
  // mmap refuses a length of 0, and an empty file needs no map.
  if (info.st_size == 0) {
    return;
  }
  void* const map = mmap(nullptr, info.st_size, PROT_READ, MAP_PRIVATE, file.get(), 0);
  if (map == MAP_FAILED) {
    fail("can't map", path);
  }
  map_ = map;
  size_ = info.st_size;
}

MappedFile::~MappedFile() {
  if (map_ != nullptr) {
    munmap(map_, size_);
  }
}

string_view MappedFile::bytes() const {
  if (map_ == nullptr) {
    return {};
  }
  return {static_cast<const char*>(map_), size_};
}
