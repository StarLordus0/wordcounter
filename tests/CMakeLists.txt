add_executable(wordcounter_tests
    test_sha256.cpp
    test_word_counter.cpp
    test_parallel.cpp
    test_integration.cpp
)
target_link_libraries(wordcounter_tests PRIVATE
    wordcounter_lib
    GTest::gtest_main
)

include(GoogleTest)
gtest_discover_tests(wordcounter_tests DISCOVERY_TIMEOUT 30)
