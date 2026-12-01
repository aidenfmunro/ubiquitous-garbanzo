#include "pwbench/algorithms/argon2id.impl.cuh"
#include "pwbench/cuda/batch.hpp"
#include "pwbench/cuda_executor.hpp"
#include "pwbench/strategies/wordlist.hpp"

#include "cuda_test_support.hpp"
#include "fixtures.hpp"
#include "temp_directory.hpp"

#include <random>

namespace {

using pwbench::Argon2id;
using pwbench::Argon2idCuda;
using pwbench::Argon2idParameters;
using pwbench::Byte;
using Argon2idCudaTest = fixtures::CudaTest;

constexpr Argon2id::salt_type salt{'p', 'w', 'b', 'e', 'n', 'c', 'h', '-',
                                   'a', 'r', 'g', 'o', 'n', '2', 'i', 'd'};
constexpr std::size_t mib = 1024 * 1024;

static_assert(!std::copy_constructible<Argon2idCuda::Session>);

Argon2id::target_type target(const pwbench::Candidate& input,
                             Argon2idParameters costs = {32, 2, 2}) {
    return Argon2id{}.make_target(fixtures::view(input), salt, costs).target;
}

TEST_F(Argon2idCudaTest, MatchesKnownBinaryVectorAndCountsWholeBatch) {
    const pwbench::Candidate input{0x61, 0x00, 0x62, 0xff};
    constexpr Argon2id::digest_type expected{0x58, 0xa5, 0xa1, 0xde, 0xbe, 0x1a, 0xd8, 0xc3,
                                             0xf2, 0xa9, 0x40, 0x5a, 0x51, 0xd3, 0x36, 0xbb,
                                             0x33, 0x69, 0x79, 0x36, 0xc4, 0xfd, 0xb8, 0xfa,
                                             0x7c, 0x4a, 0x71, 0xbc, 0xab, 0x16, 0x30, 0x36};
    fixtures::BlockStrategy source({{0}, input, {}, input}, 1);
    const auto result = pwbench::CudaExecutor::run(Argon2idCuda{}, {expected, salt, {32, 2, 2}},
                                                   source, {}, {.batch_size = 4});
    EXPECT_EQ(result.reason, pwbench::StopReason::found) << result.error;
    EXPECT_EQ(result.candidate, input);
    EXPECT_EQ(result.checks, 4U);
}

TEST_F(Argon2idCudaTest, MatchesCpuAcrossMemorySizesAndLanes) {
    constexpr Argon2idParameters costs[]{{8, 1, 1},    {27, 3, 3},   {32, 1, 4}, {512, 1, 1},
                                         {1559, 2, 3}, {4096, 3, 4}, {}};
    pwbench::Candidate input(256);
    for (std::size_t i = 0; i < input.size(); ++i) {
        input[i] = static_cast<Byte>(i);
    }
    for (const auto cost : costs) {
        SCOPED_TRACE(::testing::Message()
                     << "m=" << cost.memory_kib << " t=" << cost.iterations << " p=" << cost.lanes);
        for (const std::size_t length : {0, 72, 73, 256}) {
            SCOPED_TRACE(length);
            const pwbench::Candidate candidate(input.begin(), input.begin() + length);
            fixtures::BlockStrategy source({{0xff}, candidate}, 1);
            const auto result = pwbench::CudaExecutor::run(Argon2idCuda{}, target(candidate, cost),
                                                           source, {}, {.batch_size = 2});
            EXPECT_EQ(result.reason, pwbench::StopReason::found) << result.error;
            EXPECT_EQ(result.candidate, candidate);
            EXPECT_EQ(result.checks, 2U);
        }
    }
}

TEST_F(Argon2idCudaTest, HandlesPrehashBlockBoundariesAndLargeBinaryInputs) {
    for (const std::size_t length : {1, 71, 72, 73, 127, 128, 129, 199, 200, 201, 1'000'000}) {
        SCOPED_TRACE(length);
        pwbench::Candidate candidate(length);
        for (std::size_t i = 0; i < length; ++i) {
            candidate[i] = static_cast<Byte>(i);
        }
        fixtures::BlockStrategy source({{1}, candidate});
        const auto result = pwbench::CudaExecutor::run(Argon2idCuda{}, target(candidate), source,
                                                       {}, {.batch_size = 2});
        EXPECT_EQ(result.reason, pwbench::StopReason::found) << result.error;
        EXPECT_EQ(result.candidate, candidate);
        EXPECT_EQ(result.checks, 2U);
    }
}

TEST_F(Argon2idCudaTest, ChecksEveryDigestByteAndUsesTargetSalt) {
    const auto input = fixtures::bytes("expected");
    auto expected = target(input, {8, 1, 1});
    for (std::size_t byte = 0; byte < expected.salt.size(); ++byte) {
        expected.salt[byte] = static_cast<Byte>(byte * 17);
    }
    expected.digest = Argon2id{}.hash(fixtures::view(input), expected);
    for (std::size_t byte = 0; byte <= expected.digest.size(); ++byte) {
        SCOPED_TRACE(byte);
        auto modified = expected;
        if (byte < modified.digest.size()) {
            modified.digest[byte] ^= 1;
        }
        fixtures::BlockStrategy source({input});
        const auto result =
            pwbench::CudaExecutor::run(Argon2idCuda{}, modified, source, {}, {.batch_size = 1});
        EXPECT_EQ(result.reason, byte == expected.digest.size() ? pwbench::StopReason::found
                                                                : pwbench::StopReason::exhausted)
            << result.error;
        EXPECT_EQ(result.checks, 1U);
    }
}

TEST_F(Argon2idCudaTest, MatchesCpuForRandomBatchesAndReusesWorkspace) {
    std::mt19937 random(0xa2602);
    std::vector<pwbench::Candidate> candidates(25);
    for (std::size_t i = 1; i < candidates.size(); ++i) {
        auto& candidate = candidates[i];
        candidate.resize(1 + random() % 513);
        for (auto& byte : candidate) {
            byte = static_cast<Byte>(random());
        }
        candidate[0] = static_cast<Byte>(i);
    }
    for (const auto selected : {0U, 7U, 24U}) {
        const auto expected = target(candidates[selected], {27, 3, 3});
        for (const std::size_t batch_size : {1, 3, 7, 32}) {
            SCOPED_TRACE(::testing::Message() << selected << " batch=" << batch_size);
            fixtures::BlockStrategy source(candidates, 2);
            const auto result = pwbench::CudaExecutor::run(Argon2idCuda{}, expected, source, {},
                                                           {.batch_size = batch_size});
            EXPECT_EQ(result.reason, pwbench::StopReason::found) << result.error;
            EXPECT_EQ(result.candidate, candidates[selected]);
            EXPECT_EQ(result.checks,
                      std::min(candidates.size(), (selected / batch_size + 1) * batch_size));
        }
    }
}

TEST_F(Argon2idCudaTest, LimitsCapacityByWorkspaceIncludingAuxiliaryBuffers) {
    const auto expected = target({}, {27, 3, 3});
    constexpr std::size_t per_candidate = 24 * 1024 + 64;
    const pwbench::CudaContext context(0);
    for (const std::size_t capacity : {1, 3, 7}) {
        const Argon2idCuda algorithm(per_candidate * capacity + sizeof(unsigned));
        auto session = algorithm.create_session(expected, context, 100);
        EXPECT_EQ(session.max_batch_size(), capacity);
    }
    auto smaller = Argon2idCuda(mib).create_session(expected, context, 2);
    EXPECT_EQ(smaller.max_batch_size(), 2U);
    EXPECT_THROW(
        Argon2idCuda(per_candidate + sizeof(unsigned) - 1).create_session(expected, context, 1),
        std::invalid_argument);
}

TEST_F(Argon2idCudaTest, DefaultBudgetPreservesMemoryCostAndCapsBatchAtFifteen) {
    const Argon2id::target_type expected{{}, salt, {}};
    const pwbench::CudaContext context(0);
    auto session = Argon2idCuda{}.create_session(expected, context, 65536);
    EXPECT_EQ(session.max_batch_size(), 15U);
    EXPECT_EQ(expected.parameters.memory_kib, 65536U);
}

TEST_F(Argon2idCudaTest, ExecutorHonorsSessionCapacityAndStrictCheckLimits) {
    constexpr std::size_t per_candidate = 8 * 1024 + 64;
    const Argon2idCuda algorithm(3 * per_candidate + sizeof(unsigned));
    const auto input = fixtures::bytes("last");
    const auto expected = target(input, {8, 1, 1});
    const std::vector<pwbench::Candidate> candidates{{1}, {2}, {3}, {4}, input};
    for (const std::uint64_t limit : {2, 4, 5, 10}) {
        fixtures::BlockStrategy source(candidates, 1);
        const auto result = pwbench::CudaExecutor::run(
            algorithm, expected, source, {.max_checks = limit, .time_limit = std::nullopt});
        EXPECT_EQ(result.reason,
                  limit < 5 ? pwbench::StopReason::check_limit : pwbench::StopReason::found)
            << result.error;
        EXPECT_EQ(result.checks, std::min(limit, std::uint64_t{5}));
    }
    fixtures::BlockStrategy source({{1}, {2}, {3}});
    const auto exhausted = pwbench::CudaExecutor::run(
        algorithm, expected, source, {.max_checks = 3, .time_limit = std::nullopt});
    EXPECT_EQ(exhausted.reason, pwbench::StopReason::exhausted) << exhausted.error;
    EXPECT_EQ(exhausted.checks, 3U);
}

TEST_F(Argon2idCudaTest, RunsStreamingWordlistWithByteAndWorkBoundaries) {
    TempDirectory directory;
    const auto path = directory.write("words.txt", "alpha\r\n\n beta \nlast\r");
    const auto input = fixtures::bytes("last\r");
    pwbench::WordlistStrategy source(path, 2);
    const auto result = pwbench::CudaExecutor::run(Argon2idCuda{}, target(input), source, {},
                                                   {.batch_size = 2, .batch_bytes = 3});
    EXPECT_EQ(result.reason, pwbench::StopReason::found) << result.error;
    EXPECT_EQ(result.candidate, input);
    EXPECT_EQ(result.checks, 4U);
}

TEST_F(Argon2idCudaTest, ReturnsSmallestMatchingIndexAndOwnsTarget) {
    pwbench::CudaWorkspace workspace(0);
    auto expected = target({}, {8, 1, 1});
    auto original = Argon2idCuda{}.create_session(expected, workspace.context(), 4);
    auto session = std::move(original);
    expected.digest.fill(0);
    expected.salt.fill(0);
    expected.parameters = {0, 0, 0};
    pwbench::CudaBatch batch;
    const Byte other = 1;
    batch.append({&other, 1});
    batch.append({});
    batch.append({&other, 1});
    batch.append({});
    session.launch(workspace.upload(batch), workspace.match(), workspace.context().stream());
    EXPECT_EQ(workspace.complete(), 1U);
}

TEST_F(Argon2idCudaTest, RejectsOversizedPasswordsWithoutPoisoningContext) {
    pwbench::CudaWorkspace workspace(0);
    auto session = Argon2idCuda{}.create_session(target({}, {8, 1, 1}), workspace.context(), 2);
    pwbench::CudaBuffer<std::uint64_t> offsets(3);
    pwbench::CudaBuffer<Byte> bytes(1);
    // Synthetic lengths exercise the limit without allocating a 4 GiB password.
    const std::uint64_t lengths[]{0, 1ULL << 32, 1ULL << 32};
    ASSERT_EQ(cudaMemcpy(offsets.data(), lengths, sizeof(lengths), cudaMemcpyHostToDevice),
              cudaSuccess);
    EXPECT_THROW(session.launch({bytes.data(), offsets.data(), 2}, workspace.match(),
                                workspace.context().stream()),
                 std::length_error);
    EXPECT_EQ(cudaGetLastError(), cudaSuccess);
    pwbench::CudaBatch batch;
    batch.append({});
    session.launch(workspace.upload(batch), workspace.match(), workspace.context().stream());
    EXPECT_EQ(workspace.complete(), 0U);
}

TEST_F(Argon2idCudaTest, ValidatesCostsBudgetsAndLaunchSize) {
    const pwbench::CudaContext context(0);
    for (const Argon2idParameters costs :
         {Argon2idParameters{8, 1, 2}, {8, 0, 1}, {8, 1, 0}, {8, 1, 0x01000000}}) {
        EXPECT_THROW(Argon2idCuda{}.create_session({{}, salt, costs}, context, 1),
                     std::invalid_argument);
    }
    const auto expected = target({}, {8, 1, 1});
    EXPECT_THROW(Argon2idCuda{}.create_session(expected, context, 0), std::invalid_argument);
    EXPECT_THROW(Argon2idCuda(0).create_session(expected, context, 1), std::invalid_argument);
    auto session = Argon2idCuda{}.create_session(expected, context, 1);
    EXPECT_THROW(session.launch({nullptr, nullptr, 2}, nullptr, context.stream()),
                 std::invalid_argument);
    EXPECT_NO_THROW(session.launch({nullptr, nullptr, 0}, nullptr, context.stream()));
    fixtures::BlockStrategy source({{1}});
    const auto result = pwbench::CudaExecutor::run(Argon2idCuda(1), expected, source);
    EXPECT_EQ(result.reason, pwbench::StopReason::error);
    EXPECT_EQ(result.checks, 0U);
    EXPECT_NE(result.error.find("workspace is too small"), std::string::npos);
}

TEST(Argon2idCudaValidationTest, ZeroLimitsDoNotCreateSessionOrInitializeCuda) {
    for (const pwbench::RunLimits limits :
         {pwbench::RunLimits{.max_checks = 0, .time_limit = std::nullopt},
          {.max_checks = std::nullopt, .time_limit = std::chrono::nanoseconds{0}}}) {
        fixtures::BlockStrategy source({{1}});
        const auto result =
            pwbench::CudaExecutor::run(Argon2idCuda(0), {{}, salt, {0, 0, 0}}, source, limits,
                                       {.device = std::numeric_limits<int>::max()});
        EXPECT_EQ(result.reason, limits.max_checks ? pwbench::StopReason::check_limit
                                                   : pwbench::StopReason::time_limit);
        EXPECT_EQ(result.checks, 0U);
    }
}

}
