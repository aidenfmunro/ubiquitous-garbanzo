#include "pwbench/modules/bruteforce.hpp"
#include "pwbench/modules/md5.cuh"

#include "cuda_test_support.hpp"
#include "fixtures.hpp"

#include <future>

namespace {

using BruteforceCudaTest = fixtures::CudaTest;

pwbench::Registry registry() {
    pwbench::Registry registry;
    pwbench::register_cuda<pwbench::Md5CudaModule, pwbench::BruteforceModule>(registry);
    return registry;
}

TEST(BruteforceCudaOptionsTest, ValidatesAndHonorsZeroLimitsWithoutDeviceAccess) {
    auto registry = ::registry();
    const pwbench::Selection selection{"md5", "bruteforce", pwbench::Backend::cuda};
    EXPECT_THROW(registry.prepare(selection, {{}, {{"alphabet", "ab"}, {"length", "64"}}}),
                 std::invalid_argument);
    EXPECT_THROW(
        registry.prepare(selection, {{}, {{"alphabet", "ab"}, {"length", "2"}, {"threads", "1"}}}),
        std::invalid_argument);
    const auto prepared = registry.prepare(
        selection, {{}, {{"alphabet", "ab"}, {"length", "2"}, {"device", "2147483647"}}});
    const auto result = prepared.run({.max_checks = 0, .time_limit = std::nullopt});
    EXPECT_EQ(result.reason, pwbench::StopReason::check_limit);
    EXPECT_EQ(result.checks, 0U);
}

TEST_F(BruteforceCudaTest, PacksMutableBuffersAcrossWorkAndBatchBoundaries) {
    auto registry = ::registry();
    for (const auto& password : {"aaaaa", "abbab", "bbbbb"}) {
        const auto bytes = fixtures::bytes(password);
        for (const auto* budget : {"1", "1000"}) {
            const auto prepared = registry.prepare({"md5", "bruteforce", pwbench::Backend::cuda},
                                                   {fixtures::view(bytes),
                                                    {{"alphabet", "ab"},
                                                     {"length", "5"},
                                                     {"work-size", "3"},
                                                     {"batch-size", "7"},
                                                     {"batch-bytes", budget}}});
            const auto result = prepared.run();
            EXPECT_EQ(result.reason, pwbench::StopReason::found) << result.error;
            EXPECT_EQ(result.candidate, bytes);
            unsigned position = 0;
            for (const auto byte : bytes) {
                position = position * 2 + byte - 'a';
            }
            const auto batch = std::string_view(budget) == "1" ? 1U : 7U;
            EXPECT_EQ(result.checks, std::min(32U, (position / batch + 1) * batch));
        }
    }
}

TEST_F(BruteforceCudaTest, ExhaustsAndHonorsStrictCheckLimits) {
    auto registry = ::registry();
    const auto password = fixtures::bytes("absent");
    const auto prepared = registry.prepare(
        {"md5", "bruteforce", pwbench::Backend::cuda},
        {fixtures::view(password),
         {{"alphabet", "ab"}, {"length", "5"}, {"work-size", "3"}, {"batch-size", "7"}}});
    EXPECT_EQ(prepared.run().reason, pwbench::StopReason::exhausted);
    EXPECT_EQ(prepared.run().checks, 32U);
    for (const auto count : {0U, 1U, 6U, 7U, 8U, 31U, 32U}) {
        const auto result = prepared.run({.max_checks = count, .time_limit = std::nullopt});
        EXPECT_EQ(result.reason,
                  count == 32 ? pwbench::StopReason::exhausted : pwbench::StopReason::check_limit)
            << result.error;
        EXPECT_EQ(result.checks, count);
    }
}

TEST_F(BruteforceCudaTest, HandlesEmptyBinaryAndLongCandidates) {
    auto registry = ::registry();
    const std::string alphabet("\0\xff", 2);
    for (const auto length : {0U, 1U, 3U}) {
        const pwbench::Candidate password(length, 0xff);
        const auto prepared = registry.prepare({"md5", "bruteforce", pwbench::Backend::cuda},
                                               {fixtures::view(password),
                                                {{"alphabet", alphabet},
                                                 {"length", std::to_string(length)},
                                                 {"work-size", "1"},
                                                 {"batch-size", "3"}}});
        const auto result = prepared.run();
        EXPECT_EQ(result.reason, pwbench::StopReason::found) << result.error;
        EXPECT_EQ(result.candidate, password);
        EXPECT_EQ(result.checks, 1ULL << length);
    }
    const auto password = fixtures::bytes(std::string(512, 'x'));
    const auto prepared = registry.prepare(
        {"md5", "bruteforce", pwbench::Backend::cuda},
        {fixtures::view(password), {{"alphabet", "x"}, {"length", "512"}, {"batch-bytes", "1"}}});
    EXPECT_EQ(prepared.run().candidate, password);
}

TEST_F(BruteforceCudaTest, UsesIndependentSourcesForRepeatedAndConcurrentRuns) {
    pwbench::PreparedExperiment prepared;
    {
        auto registry = ::registry();
        const auto password = fixtures::bytes("ba");
        prepared = registry.prepare(
            {"md5", "bruteforce", pwbench::Backend::cuda},
            {fixtures::view(password),
             {{"alphabet", "ab"}, {"length", "2"}, {"work-size", "1"}, {"batch-size", "2"}}});
    }
    for (int i = 0; i < 2; ++i) {
        EXPECT_EQ(prepared.run().candidate, fixtures::bytes("ba"));
    }
    auto first = std::async(std::launch::async, [&prepared] { return prepared.run(); });
    auto second = std::async(std::launch::async, [&prepared] { return prepared.run(); });
    for (auto* future : {&first, &second}) {
        const auto result = future->get();
        EXPECT_EQ(result.reason, pwbench::StopReason::found) << result.error;
        EXPECT_EQ(result.candidate, fixtures::bytes("ba"));
        EXPECT_EQ(result.checks, 4U);
    }
}

}
