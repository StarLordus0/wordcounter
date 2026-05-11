#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace wc {

// Keys reference bytes in the source buffer; the buffer must outlive the map.
using WordFreq = std::unordered_map<std::string_view, std::size_t>;

struct WordCount {
    std::string_view word;
    std::size_t      count;
};

// SHA-256(prev || current) hex digest ends in 0..7.
[[nodiscard]] bool word_passes(std::string_view prev,
                               std::string_view current) noexcept;

// If prev_word is empty, the first word in text is skipped (no predecessor).
[[nodiscard]] WordFreq count_block(std::string_view text,
                                   std::string_view prev_word);

// num_threads == 0 picks automatically (see pick_thread_count); any positive
// value is capped by hardware_concurrency().
[[nodiscard]] WordFreq count_parallel(std::string_view text,
                                      std::size_t      num_threads = 0);

[[nodiscard]] std::size_t pick_thread_count(std::size_t text_size,
                                            std::size_t user_hint) noexcept;

// Sorted by count descending, ties broken by word ascending.
[[nodiscard]] std::vector<WordCount> sort_by_frequency(const WordFreq& freq);

} // namespace wc
