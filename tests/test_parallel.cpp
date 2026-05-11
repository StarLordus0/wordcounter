#include "word_counter.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <random>
#include <sstream>
#include <string>
#include <thread>

using namespace wc;

namespace {

std::string make_random_text(std::size_t word_count,
                             std::size_t vocab,
                             std::mt19937& rng) {
    std::ostringstream oss;
    std::uniform_int_distribution<int> word_dist(0, static_cast<int>(vocab - 1));
    std::uniform_int_distribution<int> sep_dist(1, 4);
    static constexpr char seps[] = " \t\n";
    for (std::size_t i = 0; i < word_count; ++i) {
        if (i > 0) {
            const int n = sep_dist(rng);
            for (int j = 0; j < n; ++j) oss << seps[j % 3];
        }
        oss << "w" << word_dist(rng);
    }
    return oss.str();
}

void expect_same_freq(const WordFreq& a, const WordFreq& b) {
    ASSERT_EQ(a.size(), b.size());
    for (const auto& [k, v] : a) {
        ASSERT_TRUE(b.contains(k)) << k;
        EXPECT_EQ(b.at(k), v) << k;
    }
}

} // namespace

TEST(Parallel, EmptyAndTinyAreSafe) {
    EXPECT_TRUE(count_parallel("",        4).empty());
    EXPECT_TRUE(count_parallel("oneword", 4).empty());
    EXPECT_TRUE(count_parallel("   \n\t", 4).empty());

    const auto serial = count_block("a b c d e f", {});
    expect_same_freq(serial, count_parallel("a b c d e f", 8));
}

TEST(Parallel, MatchesSerialOnFixedSample) {
    const std::string text = "alpha beta gamma alpha beta gamma alpha beta gamma "
                             "alpha beta gamma alpha beta gamma alpha beta gamma "
                             "alpha beta gamma alpha beta gamma alpha beta gamma";
    const auto serial = count_block(text, {});
    for (std::size_t n : {1u, 2u, 3u, 4u, 8u, 16u}) {
        SCOPED_TRACE(n);
        expect_same_freq(serial, count_parallel(text, n));
    }
}

// The result must be invariant under thread count, for any input.
TEST(Parallel, MatchesSerialRandomized) {
    std::mt19937 rng(0xC0FFEEu);
    for (int trial = 0; trial < 12; ++trial) {
        const std::size_t words = 200u + static_cast<std::size_t>(trial) * 800u;
        const std::size_t vocab = 20u + static_cast<std::size_t>(trial) * 7u;
        const std::string text  = make_random_text(words, vocab, rng);
        const auto serial = count_block(text, {});
        for (std::size_t n : {1u, 2u, 4u, 8u, 16u}) {
            SCOPED_TRACE("trial=" + std::to_string(trial) + " n=" + std::to_string(n));
            expect_same_freq(serial, count_parallel(text, n));
        }
    }
}

// Exceeds the 256 KB auto-threshold, exercising the actual parallel path.
TEST(Parallel, LargeInputAutoThreads) {
    std::mt19937 rng(42);
    std::string text;
    text.reserve(320u * 1024u);
    while (text.size() < 300u * 1024u) {
        text += make_random_text(500, 80, rng);
        text += ' ';
    }
    expect_same_freq(count_block(text, {}), count_parallel(text, 0));
}

TEST(PickThreads, FollowsRules) {
    const std::size_t hw = std::thread::hardware_concurrency() == 0
                               ? 1u : std::thread::hardware_concurrency();

    EXPECT_EQ(pick_thread_count(0,          0), 1u);
    EXPECT_EQ(pick_thread_count(1024,       0), 1u);
    EXPECT_EQ(pick_thread_count(1024,      32), 1u);

    EXPECT_EQ(pick_thread_count(1u << 20,   0), hw);
    EXPECT_EQ(pick_thread_count(1u << 20,   2), std::min(std::size_t{2}, hw));
    EXPECT_EQ(pick_thread_count(1u << 20, 1024), hw);
}
