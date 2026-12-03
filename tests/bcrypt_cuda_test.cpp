#include "cuda_test_support.hpp"
#include "pwbench/algorithms/bcrypt.impl.cuh"
#include "pwbench/detail/bcrypt_fixture.hpp"

namespace {

using BcryptCudaTest = fixtures::CudaTest;

void check_fixture(unsigned cost, const std::string& expected) {
    using namespace pwbench;
    EXPECT_EQ(Bcrypt::hash(detail::bcrypt_password, detail::bcrypt_salt, cost), expected);
    const auto checksum = bcrypt_cuda_fixture_checksum(cost, 0, [] { return false; });
    ASSERT_TRUE(checksum);
    EXPECT_EQ(Bcrypt::make_setting(cost, detail::bcrypt_salt) + *checksum, expected);
}

// pyca/bcrypt 5.0.0, same password and salt as the device fixture.
TEST_F(BcryptCudaTest, MatchesIndependentFixture) {
    check_fixture(4, "$2b$04$aFbgXU3hYAzgW1H3aFOfGODjUfL3t2JJnsGh4fgfQ9LsppLDeiSt2");
}

TEST_F(BcryptCudaTest, MatchesIndependentDefaultCostFixture) {
    check_fixture(12, "$2b$12$aFbgXU3hYAzgW1H3aFOfGOln1xTkOgI9riy.nrwEXBq88.cGyJygm");
}

TEST_F(BcryptCudaTest, CanStopAfterDeviceSetupBeforeSubmission) {
    unsigned polls = 0;
    EXPECT_FALSE(pwbench::bcrypt_cuda_fixture_checksum(4, 0, [&] {
        ++polls;
        return true;
    }));
    EXPECT_EQ(polls, 1U);
}

}
