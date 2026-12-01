#include "cuda_test_support.hpp"
#include "pwbench/algorithms/bcrypt.impl.cuh"

#include "pwbench/detail/bcrypt_fixture.hpp"

namespace {

using BcryptCudaTest = fixtures::CudaTest;

TEST_F(BcryptCudaTest, MatchesLibxcryptAtTwoCosts) {
    using namespace pwbench;
    for (const unsigned cost : {4U, Bcrypt::default_cost}) {
        const auto setting = Bcrypt::make_setting(cost, &detail::bcrypt_salt);
        const auto expected = Bcrypt::hash(detail::bcrypt_password, setting);
        EXPECT_EQ(setting + bcrypt_cuda_fixture_checksum(cost), expected) << "cost " << cost;
    }
}

}
