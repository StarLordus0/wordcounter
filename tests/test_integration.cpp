#include "file_io.hpp"
#include "mapped_file.hpp"
#include "word_counter.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <string>
#include <string_view>
#include <system_error>

namespace fs = std::filesystem;

namespace {

inline std::string unique_tag() {
    static std::atomic<std::uint64_t> counter{0};
    const auto n = counter.fetch_add(1, std::memory_order_relaxed);
    const auto addr = reinterpret_cast<std::uintptr_t>(&counter);
    return std::to_string(addr) + "_" + std::to_string(n);
}

class TmpDir {
public:
    TmpDir() {
        const auto root = fs::temp_directory_path();
        for (int i = 0; i < 64; ++i) {
            auto candidate = root / ("wc_it_" + unique_tag() + "_" + std::to_string(i));
            std::error_code ec;
            if (fs::create_directory(candidate, ec)) {
                dir_ = std::move(candidate);
                return;
            }
        }
        throw std::runtime_error("Failed to create temp dir");
    }
    ~TmpDir() {
        std::error_code ec;
        fs::remove_all(dir_, ec);
    }
    [[nodiscard]] const fs::path& path() const noexcept { return dir_; }

private:
    fs::path dir_;
};

void write_file(const fs::path& p, std::string_view content) {
    std::ofstream out(p, std::ios::binary | std::ios::trunc);
    ASSERT_TRUE(out.good());
    out.write(content.data(), static_cast<std::streamsize>(content.size()));
}

} // namespace

TEST(Integration, EndToEndProducesSortedOutput) {
    TmpDir tmp;
    const auto in_path  = tmp.path() / "in.txt";
    const auto out_path = tmp.path() / "out.txt";

    write_file(in_path,
        "alpha beta gamma delta alpha beta gamma alpha beta alpha\n"
        "epsilon zeta alpha beta gamma alpha epsilon zeta\n");

    const wc::MappedFile mapped(in_path);
    const auto freq   = wc::count_parallel(mapped.view(), 0);
    const auto sorted = wc::sort_by_frequency(freq);
    wc::write_results(out_path, sorted);

    std::ifstream in(out_path);
    std::string line;
    std::size_t prev_count = std::numeric_limits<std::size_t>::max();
    std::string prev_word;
    std::size_t rows = 0;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        ASSERT_FALSE(line.empty());
        const auto space = line.rfind(' ');
        ASSERT_NE(space, std::string::npos);
        const std::string word = line.substr(0, space);
        const std::size_t c = std::stoull(line.substr(space + 1));
        if (c == prev_count) {
            EXPECT_LE(prev_word, word);
        } else {
            EXPECT_LT(c, prev_count);
        }
        prev_count = c;
        prev_word  = word;
        ++rows;
    }
    EXPECT_EQ(rows, sorted.size());
}

TEST(Integration, MappedFileMissingPathThrows) {
    EXPECT_THROW({
        wc::MappedFile mapped(fs::path("definitely_does_not_exist_xyz_1234567890.txt"));
        (void) mapped.view();
    }, std::exception);
}

TEST(Integration, EmptyFileProducesEmptyResult) {
    TmpDir tmp;
    const auto in_path  = tmp.path() / "empty.txt";
    const auto out_path = tmp.path() / "empty.out";
    write_file(in_path, "");

    const wc::MappedFile mapped(in_path);
    EXPECT_EQ(mapped.size(), 0u);
    EXPECT_TRUE(mapped.view().empty());

    const auto freq   = wc::count_parallel(mapped.view(), 0);
    const auto sorted = wc::sort_by_frequency(freq);
    wc::write_results(out_path, sorted);

    EXPECT_EQ(fs::file_size(out_path), 0u);
}
