#include "pwbench/algorithms/bcrypt.impl.hpp"

#include <gtest/gtest.h>

#include <stdexcept>

namespace {

using pwbench::Bcrypt;
constexpr Bcrypt::salt_type salt{};

TEST(BcryptTest, HashesKnownFixture) {
    EXPECT_EQ(Bcrypt::make_setting(4, salt), "$2b$04$......................");
    EXPECT_EQ(Bcrypt::hash("pwbench-bcrypt", salt, 4),
              "$2b$04$......................MLxqD6lsQHAXQehQXkwXKzBMMtKQEMO");
}

TEST(BcryptTest, MatchesIndependentBinaryAndBoundaryVectors) {
    // Known answers from pyca/bcrypt 5.0.0, with a zero salt.
    EXPECT_EQ(Bcrypt::hash("", salt, 4),
              "$2b$04$......................w74bL5gU7LSJClZClCa.Pkz14aTv/XO");
    EXPECT_EQ(Bcrypt::hash(std::string_view("\0A\0\xff", 4), salt, 4),
              "$2b$04$......................u7J/JK9sfxXHdfOjuynEe7s4mmjNFUC");
    EXPECT_EQ(Bcrypt::hash(std::string(71, 'A'), salt, 4),
              "$2b$04$....................../kkTo0sJHRQF1Fv2a.CehSTIhn5l3Mu");
    EXPECT_EQ(Bcrypt::hash(std::string(72, 'A'), salt, 4),
              "$2b$04$.......................KyxKLMd5vyP1icw21wqSvz/XeB9gba");
    std::string binary;
    for (unsigned i = 0; i < 72; ++i) {
        binary.push_back(static_cast<char>(i));
    }
    EXPECT_EQ(Bcrypt::hash(binary, salt, 4),
              "$2b$04$......................WysAnLyRnl5Q1tx31t42Q.N5xYT.iNq");
}

TEST(BcryptTest, MatchesIndependentBinarySaltVector) {
    constexpr Bcrypt::salt_type binary_salt{0xff, 0x80, 0x00, 0x7f, 0xa5, 0x5a, 0xc3, 0x3c,
                                            0xde, 0xad, 0xbe, 0xef, 0x01, 0x10, 0x80, 0xfe};
    EXPECT_EQ(Bcrypt::hash(std::string_view("\x80\0a\xff", 4), binary_salt, 5),
              "$2b$05$92..d4TYuxxcpZ5t.PA.9e.NgGJ4UNg//GjvSYKmtle7GQ/7ZoHXi");
}

TEST(BcryptTest, ValidatesCostAndLengthBeforeDerivation) {
    EXPECT_THROW(Bcrypt::hash("", salt, 3), std::invalid_argument);
    EXPECT_THROW(Bcrypt::hash("", salt, 32), std::invalid_argument);
    EXPECT_THROW(Bcrypt::hash(std::string(73, 'a'), salt, 31), std::invalid_argument);
    EXPECT_EQ(Bcrypt::make_setting(31, salt), "$2b$31$......................");
}

}
