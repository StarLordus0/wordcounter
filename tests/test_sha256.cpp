#include "sha256.hpp"

#include <gtest/gtest.h>

#include <string>

using wc::Sha256;

// Reference vectors from NIST FIPS 180-4.

TEST(Sha256, EmptyString) {
    EXPECT_EQ(Sha256::to_hex(Sha256::hash("")),
              "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
}

TEST(Sha256, ShortAbc) {
    EXPECT_EQ(Sha256::to_hex(Sha256::hash("abc")),
              "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
}

TEST(Sha256, TwoBlockVector) {
    EXPECT_EQ(Sha256::to_hex(Sha256::hash(
                  "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq")),
              "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
}

TEST(Sha256, MillionA) {
    Sha256 h;
    const std::string chunk(1000, 'a');
    for (int i = 0; i < 1000; ++i) h.update(chunk);
    EXPECT_EQ(Sha256::to_hex(h.finalize()),
              "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
}

// 55/56/63/64 are the awkward lengths where padding either fits in the
// current block or spills into a fresh one. Incremental and one-shot must
// agree at every such boundary.
TEST(Sha256, PaddingBoundaries) {
    for (std::size_t len : {0u, 1u, 55u, 56u, 57u, 63u, 64u, 65u, 119u, 120u, 127u, 128u, 129u}) {
        const std::string s(len, 'a');
        const auto one = Sha256::hash(s);
        Sha256 h;
        for (char c : s) h.update(std::string_view(&c, 1));
        EXPECT_EQ(one, h.finalize()) << "len=" << len;
    }
}

TEST(Sha256, IncrementalEqualsOneShot) {
    const std::string in = "The quick brown fox jumps over the lazy dog";
    const auto one = Sha256::hash(in);
    Sha256 h;
    for (char c : in) {
        h.update(std::string_view(&c, 1));
    }
    EXPECT_EQ(one, h.finalize());
}

TEST(Sha256, TwoArgEqualsConcatenated) {
    EXPECT_EQ(Sha256::hash("hello", "world"), Sha256::hash("helloworld"));
    EXPECT_EQ(Sha256::hash("",      "world"), Sha256::hash("world"));
    EXPECT_EQ(Sha256::hash("hello", ""),      Sha256::hash("hello"));
}

TEST(Sha256, ResetReusable) {
    Sha256 h;
    h.update("first");
    (void) h.finalize();
    h.update("abc");
    EXPECT_EQ(Sha256::to_hex(h.finalize()),
              "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
}
