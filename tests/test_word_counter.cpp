#include "sha256.hpp"
#include "word_counter.hpp"

#include <gtest/gtest.h>

#include <string>
#include <string_view>

using namespace wc;

namespace {
bool passes(std::string_view a, std::string_view b) {
    const auto d = Sha256::hash(a, b);
    return (d[31] & 0x08u) == 0u;
}
} // namespace

TEST(Counter, EmptyText) {
    EXPECT_TRUE(count_block("", {}).empty());
    EXPECT_TRUE(count_block("   \t\n", {}).empty());
}

TEST(Counter, SingleWordSkipped) {
    EXPECT_TRUE(count_block("hello", {}).empty());
}

TEST(Counter, TwoWordsRespectsCondition) {
    const std::string text = "alpha beta";
    const auto freq = count_block(text, {});
    if (passes("alpha", "beta")) {
        ASSERT_EQ(freq.size(), 1u);
        EXPECT_EQ(freq.at("beta"), 1u);
    } else {
        EXPECT_TRUE(freq.empty());
    }
}

TEST(Counter, ExternalPrevWordTreatsFirstAsCheckable) {
    const auto freq = count_block("beta", "alpha");
    if (passes("alpha", "beta")) {
        ASSERT_EQ(freq.size(), 1u);
        EXPECT_EQ(freq.at("beta"), 1u);
    } else {
        EXPECT_TRUE(freq.empty());
    }
}

TEST(Counter, WhitespaceVarieties) {
    const auto a = count_block("a b c d e",         {});
    const auto b = count_block("a\tb\nc\rd\fe",     {});
    const auto c = count_block("a\n\nb  c\t\td\n e",{});
    EXPECT_EQ(a, b);
    EXPECT_EQ(a, c);
}

TEST(Counter, OnlyExpectedWordsAppear) {
    const std::string text = "a b c b c b c";
    const auto freq = count_block(text, {});
    std::size_t total = 0;
    for (const auto& [k, v] : freq) {
        EXPECT_TRUE(k == "b" || k == "c");
        total += v;
    }
    EXPECT_LE(total, 6u);
}

TEST(Counter, CountsMatchManualSimulation) {
    const std::string text = "alpha beta gamma alpha gamma beta alpha";
    const auto freq = count_block(text, {});

    const std::vector<std::string> words = {
        "alpha","beta","gamma","alpha","gamma","beta","alpha"
    };
    std::unordered_map<std::string, std::size_t> expected;
    for (std::size_t i = 1; i < words.size(); ++i) {
        if (passes(words[i - 1], words[i])) ++expected[words[i]];
    }

    EXPECT_EQ(freq.size(), expected.size());
    for (const auto& [k, v] : expected) {
        ASSERT_TRUE(freq.contains(k)) << k;
        EXPECT_EQ(freq.at(k), v) << k;
    }
}

TEST(Sort, ByFrequencyDescThenAlpha) {
    static const std::string a = "a", b = "b", c = "c", d = "d";
    WordFreq freq{
        {a, 1}, {b, 3}, {c, 3}, {d, 2}
    };
    const auto s = sort_by_frequency(freq);
    ASSERT_EQ(s.size(), 4u);
    EXPECT_EQ(s[0].word, "b"); EXPECT_EQ(s[0].count, 3u);
    EXPECT_EQ(s[1].word, "c"); EXPECT_EQ(s[1].count, 3u);
    EXPECT_EQ(s[2].word, "d"); EXPECT_EQ(s[2].count, 2u);
    EXPECT_EQ(s[3].word, "a"); EXPECT_EQ(s[3].count, 1u);
}

// Cross-check word_passes against the literal hex-digit form of the rule.
TEST(WordPasses, MatchesLowNibbleRule) {
    const char* prevs[]    = {"a", "abc", "hello", "Lorem"};
    const char* currents[] = {"x", "world", "ipsum", "abc"};
    for (const char* a : prevs) {
        for (const char* b : currents) {
            const auto hex = Sha256::to_hex(Sha256::hash(a, b));
            const char last = hex.back();
            const bool by_hex   = (last >= '0' && last <= '7');
            const bool by_logic = word_passes(a, b);
            EXPECT_EQ(by_hex, by_logic) << a << '+' << b;
        }
    }
}
