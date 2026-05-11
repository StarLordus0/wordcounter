#include "file_io.hpp"

#include <array>
#include <charconv>
#include <cerrno>
#include <fstream>
#include <limits>
#include <string>
#include <system_error>

namespace wc {
namespace {

// Reserve hint for the line buffer: "<word> <count>\n" averages near this.
constexpr std::size_t kAvgLineBytes = 24;

// Enough decimal digits to hold any std::size_t on any supported platform.
constexpr std::size_t kMaxDigits10ForSizeT =
    std::numeric_limits<std::size_t>::digits10 + 2;

} // namespace

// Numbers are formatted with std::to_chars (no locale, no allocations,
// no format-string parsing). std::format_to would read better, but the
// project favours the lowest-level primitive in hot paths; swapping to
// format_to is a one-line change if that ever stops being a priority.
void write_results(const std::filesystem::path&  path,
                   const std::vector<WordCount>& results) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) {
        throw std::system_error(errno, std::generic_category(),
                                "Cannot open output file: " + path.string());
    }

    std::string buf;
    buf.reserve(results.size() * kAvgLineBytes);

    std::array<char, kMaxDigits10ForSizeT> num_buf{};
    for (const auto& entry : results) {
        buf.append(entry.word.data(), entry.word.size());
        buf.push_back(' ');
        auto [end, ec] = std::to_chars(num_buf.data(),
                                       num_buf.data() + num_buf.size(),
                                       entry.count);
        if (ec != std::errc{}) {
            throw std::system_error(std::make_error_code(ec),
                                    "to_chars failed while formatting count");
        }
        buf.append(num_buf.data(), static_cast<std::size_t>(end - num_buf.data()));
        buf.push_back('\n');
    }

    if (!buf.empty()) {
        out.write(buf.data(), static_cast<std::streamsize>(buf.size()));
    }
    if (!out) {
        throw std::system_error(errno, std::generic_category(),
                                "Failed to write output file: " + path.string());
    }
}

} // namespace wc
