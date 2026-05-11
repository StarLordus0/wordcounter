#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace wc {

class Sha256 {
public:
    using Digest = std::array<std::uint8_t, 32>;

    Sha256() noexcept { reset(); }

    void reset() noexcept;
    void update(std::string_view data) noexcept;
    void update(const std::uint8_t* data, std::size_t len) noexcept;
    [[nodiscard]] Digest finalize() noexcept;

    [[nodiscard]] static Digest hash(std::string_view sv) noexcept;
    [[nodiscard]] static Digest hash(std::string_view a, std::string_view b) noexcept;
    [[nodiscard]] static std::string to_hex(const Digest& d);

private:
    void process_block(const std::uint8_t* block) noexcept;

    std::array<std::uint32_t, 8> state_{};
    std::array<std::uint8_t, 64>  buffer_{};
    std::uint64_t                 bit_count_{0};
    std::size_t                   buffer_len_{0};
};

} // namespace wc
