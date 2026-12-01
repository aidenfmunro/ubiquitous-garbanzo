#include "pwbench/algorithms/bcrypt.impl.hpp"

#include <gtest/gtest.h>

#include <stdexcept>

namespace {

using pwbench::Bcrypt;

TEST(BcryptTest, HashesKnownFixture) {
    constexpr Bcrypt::salt_type salt{};
    const auto setting = Bcrypt::make_setting(4, &salt);
    EXPECT_EQ(setting, "$2b$04$......................");
    EXPECT_EQ(Bcrypt::hash("pwbench-bcrypt", setting),
              "$2b$04$......................MLxqD6lsQHAXQehQXkwXKzBMMtKQEMO");
}

TEST(BcryptTest, RejectsInvalidCostAndUnsupportedPasswordBytes) {
    EXPECT_THROW(Bcrypt::make_setting(3), std::invalid_argument);
    EXPECT_THROW(Bcrypt::make_setting(32), std::invalid_argument);
    constexpr Bcrypt::salt_type salt{};
    const auto setting = Bcrypt::make_setting(4, &salt);
    EXPECT_THROW(Bcrypt::hash(std::string_view("a\0b", 3), setting), std::invalid_argument);
    EXPECT_THROW(Bcrypt::hash(std::string(73, 'a'), setting), std::invalid_argument);
}

}
