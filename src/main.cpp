#include "file_io.hpp"
#include "mapped_file.hpp"
#include "word_counter.hpp"

#include <cstdlib>
#include <exception>
#include <iostream>
#include <string>

namespace {

void print_usage(const char* prog) {
    std::cerr <<
        "Usage: " << prog << " <input> <output> [num_threads]\n"
        "  Counts word frequencies in <input>, keeping only words whose\n"
        "  SHA-256(prev_word + current_word) hex ends with a digit in 0..7.\n"
        "  Result is written to <output>, sorted by frequency descending.\n"
        "  num_threads: 0 (default) = auto (hardware_concurrency, capped by input size).\n";
}

std::size_t parse_threads(const char* s) {
    try {
        const long v = std::stol(s);
        if (v < 0) throw std::invalid_argument("negative");
        return static_cast<std::size_t>(v);
    } catch (...) {
        throw std::invalid_argument(std::string("Invalid num_threads: ") + s);
    }
}

} // namespace

int main(int argc, char** argv) {
    try {
        if (argc < 3 || argc > 4) {
            print_usage(argc > 0 ? argv[0] : "words_counter");
            return EXIT_FAILURE;
        }
        const std::filesystem::path input  = argv[1];
        const std::filesystem::path output = argv[2];
        const std::size_t threads = (argc == 4) ? parse_threads(argv[3]) : 0;

        const wc::MappedFile mapped(input);
        const auto freq   = wc::count_parallel(mapped.view(), threads);
        const auto sorted = wc::sort_by_frequency(freq);
        wc::write_results(output, sorted);
        return EXIT_SUCCESS;
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << '\n';
        return EXIT_FAILURE;
    }
}
