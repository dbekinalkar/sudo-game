#include "storage.hpp"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <system_error>
#include <utility>

#ifdef _WIN32
#define NOMINMAX
#include <io.h>
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace sudo_game {
namespace {

[[noreturn]] void file_error(std::string_view action,
                             const std::filesystem::path &path) {
  throw std::runtime_error(std::string(action) + ": " + path.string());
}

class TemporaryRecord {
public:
  explicit TemporaryRecord(const std::filesystem::path &destination) {
#ifdef _WIN32
    std::array<wchar_t, MAX_PATH> temporary{};
    if (!GetTempFileNameW(destination.parent_path().c_str(), L"sud", 0,
                          temporary.data()))
      file_error("Cannot create temporary match record", destination);
    path_ = temporary.data();
    file_ = _wfopen(path_.c_str(), L"wb");
#else
    auto name = destination.string() + ".tmp.XXXXXX";
    const int fd = mkstemp(name.data());
    if (fd < 0)
      file_error("Cannot create temporary match record", destination);
    path_ = name;
    file_ = fdopen(fd, "wb");
    if (!file_)
      close(fd);
#endif
    if (!file_) {
      std::error_code error;
      std::filesystem::remove(path_, error);
      file_error("Cannot open temporary match record", path_);
    }
  }

  ~TemporaryRecord() {
    if (file_)
      std::fclose(file_);
    if (!path_.empty()) {
      std::error_code error;
      std::filesystem::remove(path_, error);
    }
  }

  void write(std::string_view contents,
             const std::filesystem::path &destination) {
    if (std::fwrite(contents.data(), 1, contents.size(), file_) !=
            contents.size() ||
        std::fflush(file_) != 0)
      file_error("Cannot write match record", path_);
#ifdef _WIN32
    if (_commit(_fileno(file_)) != 0)
#else
    if (fsync(fileno(file_)) != 0)
#endif
      file_error("Cannot sync match record", path_);
    if (std::fclose(std::exchange(file_, nullptr)) != 0)
      file_error("Cannot close match record", path_);
#ifdef _WIN32
    if (!MoveFileExW(path_.c_str(), destination.c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
      file_error("Cannot replace match record", destination);
#else
    std::filesystem::rename(path_, destination);
    const int directory = open(destination.parent_path().c_str(),
                               O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (directory >= 0) {
      fsync(directory);
      close(directory);
    }
#endif
    path_.clear();
  }

private:
  std::filesystem::path path_;
  std::FILE *file_ = nullptr;
};

}  // namespace

MatchStorage::MatchStorage(std::filesystem::path path)
    : path_(std::filesystem::absolute(std::move(path))) {
  path_ =
      std::filesystem::weakly_canonical(path_.parent_path()) / path_.filename();
  if (std::filesystem::is_symlink(std::filesystem::symlink_status(path_)))
    file_error("Match record path is a symbolic link", path_);
  auto lock_path = path_;
  lock_path += ".lock";
#ifdef _WIN32
  const auto handle =
      CreateFileW(lock_path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                  OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (handle == INVALID_HANDLE_VALUE)
    file_error("Cannot lock match record", path_);
  lock_ = reinterpret_cast<std::intptr_t>(handle);
#else
  const int fd =
      open(lock_path.c_str(), O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW,
           S_IRUSR | S_IWUSR);
  if (fd < 0)
    file_error("Cannot open match lock", lock_path);
  if (flock(fd, LOCK_EX | LOCK_NB) != 0) {
    close(fd);
    file_error("Match record is already in use", path_);
  }
  lock_ = fd;
#endif
}

MatchStorage::~MatchStorage() {
#ifdef _WIN32
  CloseHandle(reinterpret_cast<HANDLE>(lock_));
#else
  close(static_cast<int>(lock_));
#endif
}

std::optional<MatchSession> MatchStorage::load() const {
  if (!std::filesystem::exists(path_))
    return std::nullopt;
  if (!std::filesystem::is_regular_file(path_) ||
      std::filesystem::file_size(path_) > 32 * 1024 * 1024)
    file_error("Invalid match record", path_);
  std::ifstream input(path_, std::ios::binary);
  const auto record = read_match_record(input);
  if (!record)
    file_error("Invalid match record", path_);
  auto session = MatchSession::replay(*record);
  if (!session)
    file_error("Cannot replay match record", path_);
  return session;
}

void MatchStorage::save(const MatchRecord &record) const {
  std::ostringstream output;
  if (!write_match_record(output, record))
    file_error("Cannot serialize match record", path_);
  TemporaryRecord temporary(path_);
  temporary.write(std::move(output).str(), path_);
}

std::vector<std::string> MatchStorage::seat_codes(std::size_t players) const {
  if (players < 2 || players > max_seats)
    throw std::invalid_argument("Invalid seat count for the match record.");
  auto key_path = path_;
  key_path += ".seats";
  std::vector<std::string> codes;
  const auto valid = [](std::string_view code) {
    return code.size() == 32 &&
           code.find_first_not_of("0123456789abcdef") == std::string_view::npos;
  };
  if (std::filesystem::exists(key_path)) {
    if (std::filesystem::is_symlink(
            std::filesystem::symlink_status(key_path)) ||
        !std::filesystem::is_regular_file(key_path) ||
        std::filesystem::file_size(key_path) != 33 * players)
      file_error("Invalid seat code file", key_path);
    std::ifstream input(key_path);
    for (std::size_t seat = 0; seat < players; ++seat) {
      std::string code;
      if (!(input >> code) || !valid(code) ||
          std::ranges::find(codes, code) != codes.end())
        file_error("Invalid seat code file", key_path);
      codes.push_back(std::move(code));
    }
    input >> std::ws;
    if (!input.eof() || input.bad())
      file_error("Invalid seat code file", key_path);
    return codes;
  }

  std::random_device randomness;
  std::uniform_int_distribution<unsigned> digit(0, 15);
  constexpr std::string_view hex = "0123456789abcdef";
  const auto generate = [&] {
    std::string result;
    for (int index = 0; index < 32; ++index)
      result += hex[digit(randomness)];
    return result;
  };
  std::string contents;
  while (codes.size() < players) {
    auto code = generate();
    if (std::ranges::find(codes, code) != codes.end())
      continue;
    contents += code + '\n';
    codes.push_back(std::move(code));
  }
  TemporaryRecord temporary(key_path);
  temporary.write(contents, key_path);
  return codes;
}

}  // namespace sudo_game
