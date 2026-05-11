#include "mapped_file.hpp"

#include <stdexcept>
#include <system_error>
#include <utility>

#ifdef _WIN32
#  include <windows.h>
#else
#  include <fcntl.h>
#  include <sys/mman.h>
#  include <sys/stat.h>
#  include <unistd.h>
#  include <cerrno>
#endif

namespace wc {

#ifdef _WIN32

namespace {
[[noreturn]] void throw_winerr(const std::string& msg) {
    throw std::system_error(static_cast<int>(::GetLastError()),
                            std::system_category(), msg);
}
} // namespace

MappedFile::MappedFile(const std::filesystem::path& path) {
    HANDLE hFile = ::CreateFileW(path.c_str(),
                                 GENERIC_READ,
                                 FILE_SHARE_READ,
                                 nullptr,
                                 OPEN_EXISTING,
                                 FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN,
                                 nullptr);
    if (hFile == INVALID_HANDLE_VALUE) {
        throw_winerr("CreateFileW failed for: " + path.string());
    }

    LARGE_INTEGER fsize{};
    if (!::GetFileSizeEx(hFile, &fsize)) {
        ::CloseHandle(hFile);
        throw_winerr("GetFileSizeEx failed for: " + path.string());
    }
    size_ = static_cast<std::size_t>(fsize.QuadPart);

    if (size_ == 0) {
        // CreateFileMapping refuses 0-byte files; leave data_ null.
        ::CloseHandle(hFile);
        return;
    }

    HANDLE hMap = ::CreateFileMappingW(hFile, nullptr, PAGE_READONLY, 0, 0, nullptr);
    ::CloseHandle(hFile);
    if (!hMap) {
        size_ = 0;
        throw_winerr("CreateFileMappingW failed for: " + path.string());
    }

    void* view = ::MapViewOfFile(hMap, FILE_MAP_READ, 0, 0, 0);
    if (!view) {
        ::CloseHandle(hMap);
        size_ = 0;
        throw_winerr("MapViewOfFile failed for: " + path.string());
    }

    data_    = view;
    mapping_ = hMap;
}

void MappedFile::release() noexcept {
    if (data_) {
        ::UnmapViewOfFile(data_);
        data_ = nullptr;
    }
    if (mapping_) {
        ::CloseHandle(mapping_);
        mapping_ = nullptr;
    }
    size_ = 0;
}

MappedFile::MappedFile(MappedFile&& other) noexcept
    : data_(other.data_), size_(other.size_), mapping_(other.mapping_) {
    other.data_ = nullptr;
    other.size_ = 0;
    other.mapping_ = nullptr;
}

MappedFile& MappedFile::operator=(MappedFile&& other) noexcept {
    if (this != &other) {
        release();
        data_ = other.data_;
        size_ = other.size_;
        mapping_ = other.mapping_;
        other.data_ = nullptr;
        other.size_ = 0;
        other.mapping_ = nullptr;
    }
    return *this;
}

#else // POSIX

namespace {
[[noreturn]] void throw_errno(const std::string& msg) {
    throw std::system_error(errno, std::generic_category(), msg);
}
} // namespace

MappedFile::MappedFile(const std::filesystem::path& path) {
    int fd = ::open(path.c_str(), O_RDONLY);
    if (fd < 0) {
        throw_errno("open failed for: " + path.string());
    }
    struct stat st{};
    if (::fstat(fd, &st) < 0) {
        const int err = errno;
        ::close(fd);
        throw std::system_error(err, std::generic_category(),
                                "fstat failed for: " + path.string());
    }
    size_ = static_cast<std::size_t>(st.st_size);
    if (size_ == 0) {
        ::close(fd);
        return;
    }
    void* p = ::mmap(nullptr, size_, PROT_READ, MAP_PRIVATE, fd, 0);
    ::close(fd);
    if (p == MAP_FAILED) {
        size_ = 0;
        throw_errno("mmap failed for: " + path.string());
    }
    data_ = p;
#ifdef MADV_SEQUENTIAL
    ::madvise(p, size_, MADV_SEQUENTIAL);
#endif
#ifdef MADV_WILLNEED
    ::madvise(p, size_, MADV_WILLNEED);
#endif
}

void MappedFile::release() noexcept {
    if (data_) {
        ::munmap(data_, size_);
        data_ = nullptr;
    }
    size_ = 0;
}

MappedFile::MappedFile(MappedFile&& other) noexcept
    : data_(other.data_), size_(other.size_) {
    other.data_ = nullptr;
    other.size_ = 0;
}

MappedFile& MappedFile::operator=(MappedFile&& other) noexcept {
    if (this != &other) {
        release();
        data_ = other.data_;
        size_ = other.size_;
        other.data_ = nullptr;
        other.size_ = 0;
    }
    return *this;
}

#endif

MappedFile::~MappedFile() {
    release();
}

} // namespace wc
