#pragma once

#include "word_counter.hpp"

#include <filesystem>
#include <vector>

namespace wc {

// Write "word<space>count\n" lines to path. Throws on I/O error.
void write_results(const std::filesystem::path&  path,
                   const std::vector<WordCount>& results);

} // namespace wc
