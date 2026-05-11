#include "word_counter.hpp"

#include "sha256.hpp"

#include <algorithm>
#include <future>
#include <thread>

namespace wc {
namespace {

inline bool is_sep(char c) noexcept {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v';
}

inline std::size_t skip_seps(std::string_view t, std::size_t pos) noexcept {
    while (pos < t.size() && is_sep(t[pos])) ++pos;
    return pos;
}

inline std::size_t find_word_end(std::string_view t, std::size_t pos) noexcept {
    while (pos < t.size() && !is_sep(t[pos])) ++pos;
    return pos;
}

// Splits text into n blocks at separator positions so that no word is cut.
// Returned offsets are sorted and deduplicated: {0, b1, ..., text.size()}.
std::vector<std::size_t> compute_boundaries(std::string_view text, std::size_t n) {
    std::vector<std::size_t> b;
    b.reserve(n + 1);
    b.push_back(0);
    if (n <= 1 || text.empty()) {
        b.push_back(text.size());
        return b;
    }
    const std::size_t chunk = text.size() / n;
    for (std::size_t i = 1; i < n; ++i) {
        std::size_t pos = i * chunk;
        while (pos < text.size() && !is_sep(text[pos])) ++pos;
        b.push_back(pos);
    }
    b.push_back(text.size());
    b.erase(std::unique(b.begin(), b.end()), b.end());
    return b;
}

// Last word ending at or before `end` in text. Empty if there isn't one.
std::string_view find_prev_word(std::string_view text, std::size_t end) noexcept {
    if (end == 0) return {};
    std::size_t e = end;
    while (e > 0 && is_sep(text[e - 1])) --e;
    if (e == 0) return {};
    std::size_t s = e;
    while (s > 0 && !is_sep(text[s - 1])) --s;
    return text.substr(s, e - s);
}

} // namespace

bool word_passes(std::string_view prev, std::string_view current) noexcept {
    const auto d = Sha256::hash(prev, current);
    // The last hex digit is the low nibble of d[31]; values 0..7 have bit 3 clear.
    return (d[31] & 0x08u) == 0u;
}

WordFreq count_block(std::string_view text, std::string_view prev_word) {
    WordFreq freq;
    freq.reserve(text.size() / 8 + 16);

    std::string_view prev = prev_word;
    std::size_t pos = 0;
    while (pos < text.size()) {
        pos = skip_seps(text, pos);
        if (pos >= text.size()) break;
        const std::size_t end = find_word_end(text, pos);
        const std::string_view word = text.substr(pos, end - pos);

        if (!prev.empty() && word_passes(prev, word)) {
            ++freq[word];
        }
        prev = word;
        pos = end;
    }
    return freq;
}

std::size_t pick_thread_count(std::size_t text_size, std::size_t user_hint) noexcept {
    // Below this threshold the cost of spawning + merging exceeds the work.
    constexpr std::size_t kMinForParallel = 256u * 1024u;

    std::size_t hw = std::thread::hardware_concurrency();
    if (hw == 0) hw = 1;

    if (text_size < kMinForParallel) return 1;
    if (user_hint == 0)              return hw;
    return std::min(user_hint, hw);
}

WordFreq count_parallel(std::string_view text, std::size_t num_threads) {
    const std::size_t n = pick_thread_count(text.size(), num_threads);
    if (n <= 1) {
        return count_block(text, {});
    }

    auto boundaries = compute_boundaries(text, n);
    const std::size_t blocks = boundaries.size() - 1;
    if (blocks <= 1) {
        return count_block(text, {});
    }

    std::vector<std::future<WordFreq>> futures;
    futures.reserve(blocks);
    for (std::size_t i = 0; i < blocks; ++i) {
        const std::string_view block_view =
            text.substr(boundaries[i], boundaries[i + 1] - boundaries[i]);
        const std::string_view prev =
            (i == 0) ? std::string_view{} : find_prev_word(text, boundaries[i]);
        futures.emplace_back(std::async(std::launch::async, count_block, block_view, prev));
    }

    WordFreq total;
    for (auto& fut : futures) {
        WordFreq part = fut.get();
        if (total.empty()) {
            total = std::move(part);
        } else {
            total.reserve(total.size() + part.size());
            for (const auto& [word, count] : part) total[word] += count;
        }
    }
    return total;
}

std::vector<WordCount> sort_by_frequency(const WordFreq& freq) {
    std::vector<WordCount> out;
    out.reserve(freq.size());
    for (const auto& [word, count] : freq) {
        out.push_back({word, count});
    }
    std::sort(out.begin(), out.end(), [](const WordCount& a, const WordCount& b) {
        if (a.count != b.count) return a.count > b.count;
        return a.word < b.word;
    });
    return out;
}

} // namespace wc
