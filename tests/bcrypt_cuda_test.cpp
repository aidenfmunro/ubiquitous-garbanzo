#include "cuda_test_support.hpp"
#include "pwbench/algorithms/bcrypt.impl.cuh"
#include "pwbench/cuda_executor.hpp"
#include "pwbench/strategies/wordlist.hpp"
#include "temp_directory.hpp"

#include <chrono>

std::array<std::string, 4> bcrypt_cuda_known_checksums(bool packed);

namespace {

using namespace pwbench;
using namespace std::chrono_literals;
using BcryptCudaTest = fixtures::CudaTest;

TEST_F(BcryptCudaTest, MatchesIndependentVectorsInBothLayouts) {
    const std::array<std::string, 4> expected{
        ".NgGJ4UNg//GjvSYKmtle7GQ/7ZoHXi", "NJKmGlnCwnYtEo0kyJc1Yk4txAINTfm",
        "SgBBXWIDTKBjf/bVJqAm.dCQ9aUSyi.", "22nFSR3LRClpf3FJoeFdkIy.WR9aGZ6"};
    EXPECT_EQ(bcrypt_cuda_known_checksums(false), expected);
    EXPECT_EQ(bcrypt_cuda_known_checksums(true), expected);
}

TEST_F(BcryptCudaTest, ExhaustsSeveralBatchesWithoutMatching) {
    TempDirectory directory;
    auto path =
        directory.write("inputs.txt", std::string("\na\0b\n", 5) + std::string(72, 'x') + "\nz\n");
    const Bcrypt::target_type parameters{{}, 4};
    for (const auto& limits : {RunLimits{}, RunLimits{3, std::nullopt}}) {
        WordlistStrategy words(path, 3);
        const auto result = CudaExecutor::run(BcryptCuda{}, parameters, words, limits,
                                              {.batch_size = 2, .batch_bytes = 4});
        EXPECT_EQ(result.reason,
                  limits.max_checks ? StopReason::check_limit : StopReason::exhausted)
            << result.error;
        EXPECT_EQ(result.checks, limits.max_checks.value_or(4));
        EXPECT_FALSE(result.candidate);
    }
}

TEST_F(BcryptCudaTest, RejectsOversizedInputWithoutConfirmingFailedBatch) {
    TempDirectory directory;
    const auto path = directory.write("inputs.txt", "ok\n" + std::string(73, 'x') + '\n');
    WordlistStrategy words(path);
    const auto result = CudaExecutor::run(BcryptCuda{}, {{}, 4}, words, {}, {.batch_size = 1});
    EXPECT_EQ(result.reason, StopReason::error);
    EXPECT_EQ(result.error, "bcrypt password exceeds 72 bytes");
    EXPECT_EQ(result.checks, 1U);
    EXPECT_FALSE(result.candidate);
}

TEST_F(BcryptCudaTest, HandlesPartialPackedBlock) {
    const CudaContext context(0);
    const auto sm = static_cast<std::size_t>(context.properties().multiProcessorCount);
    // Four blocks of four hashes per SM, plus a partial last block.
    const auto count = sm * 16 + 1;
    std::string input;
    for (std::size_t i = 0; i < count; ++i) {
        input += "word\n";
    }
    TempDirectory directory;
    const auto path = directory.write("inputs.txt", input);
    WordlistStrategy words(path);
    const auto result = CudaExecutor::run(BcryptCuda{}, {{}, 4}, words, {}, {.batch_size = count});
    ASSERT_EQ(result.reason, StopReason::exhausted) << result.error;
    EXPECT_EQ(result.checks, count);
    EXPECT_FALSE(result.candidate);

    input.replace(input.size() - 5, 4, std::string(73, 'x'));
    const auto bad_path = directory.write("oversized.txt", input);
    WordlistStrategy bad_words(bad_path);
    const auto bad = CudaExecutor::run(BcryptCuda{}, {{}, 4}, bad_words, {}, {.batch_size = count});
    EXPECT_EQ(bad.reason, StopReason::error);
    EXPECT_EQ(bad.error, "bcrypt password exceeds 72 bytes");
    EXPECT_EQ(bad.checks, 0U);
}

TEST(BcryptCudaLimits, ZeroLimitsBypassDeviceAccess) {
    TempDirectory directory;
    const auto path = directory.write("inputs.txt", "alpha\n");
    for (const auto& [limit, reason] : {std::pair{RunLimits{0, -1ns}, StopReason::error},
                                        std::pair{RunLimits{0, 0ns}, StopReason::check_limit},
                                        std::pair{RunLimits{1, 0ns}, StopReason::time_limit}}) {
        WordlistStrategy words(path);
        const auto result =
            CudaExecutor::run(BcryptCuda{}, {{}, 4}, words, limit, {.device = 2147483647});
        EXPECT_EQ(result.reason, reason) << result.error;
        EXPECT_EQ(result.checks, 0U);
        EXPECT_FALSE(result.candidate);
    }
}

}
