#pragma once

#include <cstddef>
#include <filesystem>
#include <string_view>

namespace wc {

// Read-only memory-mapped file. The view() is valid until destruction.
class MappedFile {
public:
    explicit MappedFile(const std::filesystem::path& path);
    ~MappedFile();

    MappedFile(const MappedFile&)            = delete;
    MappedFile& operator=(const MappedFile&) = delete;

    MappedFile(MappedFile&& other) noexcept;
    MappedFile& operator=(MappedFile&& other) noexcept;

    [[nodiscard]] std::string_view view() const noexcept {
        return data_ ? std::string_view{static_cast<const char*>(data_), size_}
                     : std::string_view{};
    }
    [[nodiscard]] std::size_t size() const noexcept { return size_; }
    [[nodiscard]] bool        empty() const noexcept { return size_ == 0; }

private:
    void release() noexcept;

    void*       data_ = nullptr;
    std::size_t size_ = 0;
#ifdef _WIN32
    void*       mapping_ = nullptr; // HANDLE
#endif
};

} // namespace wc
