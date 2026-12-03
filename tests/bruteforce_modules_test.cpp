#include "pwbench/cpu_module.hpp"
#include "pwbench/modules/bruteforce.hpp"
#include "pwbench/modules/md5.hpp"

#include "fixtures.hpp"

#include <gtest/gtest.h>

#include <future>

namespace {

pwbench::Registry registry() {
    pwbench::Registry registry;
    pwbench::register_cpu<pwbench::Md5Module, pwbench::BruteforceModule>(registry);
    return registry;
}

TEST(BruteforceModulesTest, ValidatesRequiredAndForeignParametersBeforeRunning) {
    auto registry = ::registry();
    const pwbench::Selection selection{"md5", "bruteforce", pwbench::Backend::cpu};
    EXPECT_THROW(registry.prepare(selection, {{}, {}}), std::invalid_argument);
    for (const auto& parameters : std::vector<pwbench::Parameters>{
             {{"alphabet", "ab"}},
             {{"length", "2"}},
             {{"alphabet", ""}, {"length", "0"}},
             {{"alphabet", "aba"}, {"length", "2"}},
             {{"alphabet", "ab"}, {"length", "64"}},
             {{"alphabet", "ab"}, {"length", "-1"}},
             {{"alphabet", "ab"}, {"length", ""}},
             {{"alphabet", "ab"}, {"length", "1x"}},
             {{"alphabet", "ab"}, {"length", "18446744073709551616"}},
             {{"alphabet", "ab"}, {"length", "2"}, {"work-size", "0"}},
             {{"alphabet", "ab"}, {"length", "2"}, {"work-size", "-1"}},
             {{"alphabet", "ab"}, {"length", "2"}, {"work-size", "18446744073709551616"}},
             {{"alphabet", "ab"}, {"length", "2"}, {"wordlist", "unused"}}}) {
        EXPECT_THROW(registry.prepare(selection, {{}, parameters}), std::invalid_argument);
    }
}

TEST(BruteforceModulesTest, FindsFirstMiddleAndLastCandidate) {
    auto registry = ::registry();
    for (const auto& password : {"aaa", "bab", "bbb"}) {
        const auto bytes = fixtures::bytes(password);
        const auto prepared = registry.prepare(
            {"md5", "bruteforce", pwbench::Backend::cpu},
            {fixtures::view(bytes), {{"alphabet", "ab"}, {"length", "3"}, {"work-size", "3"}}});
        const auto result = prepared.run();
        EXPECT_EQ(result.reason, pwbench::StopReason::found) << result.error;
        EXPECT_EQ(result.candidate, bytes);
        const auto index = (password[0] - 'a') * 4 + (password[1] - 'a') * 2 + password[2] - 'a';
        EXPECT_EQ(result.checks, index + 1);
    }
}

TEST(BruteforceModulesTest, ExhaustsAndHonorsStrictLimitsWithMultipleThreads) {
    auto registry = ::registry();
    const auto password = fixtures::bytes("absent");
    const auto prepared = registry.prepare(
        {"md5", "bruteforce", pwbench::Backend::cpu},
        {fixtures::view(password),
         {{"alphabet", "ab"}, {"length", "8"}, {"work-size", "3"}, {"threads", "4"}}});
    const auto full = prepared.run();
    EXPECT_EQ(full.reason, pwbench::StopReason::exhausted) << full.error;
    EXPECT_EQ(full.checks, 256U);
    for (const auto count : {0U, 1U, 17U, 255U}) {
        const auto limited = prepared.run({.max_checks = count, .time_limit = std::nullopt});
        EXPECT_EQ(limited.reason, pwbench::StopReason::check_limit) << limited.error;
        EXPECT_EQ(limited.checks, count);
    }
    const auto timed =
        prepared.run({.max_checks = std::nullopt, .time_limit = std::chrono::nanoseconds{0}});
    EXPECT_EQ(timed.reason, pwbench::StopReason::time_limit);
    EXPECT_EQ(timed.checks, 0U);
}

TEST(BruteforceModulesTest, HandlesEmptyBinaryAndLongCandidates) {
    auto registry = ::registry();
    const std::string alphabet("\0\xff", 2);
    for (const auto length : {0U, 1U, 3U}) {
        const pwbench::Candidate password(length, 0xff);
        const auto prepared = registry.prepare(
            {"md5", "bruteforce", pwbench::Backend::cpu},
            {fixtures::view(password),
             {{"alphabet", alphabet}, {"length", std::to_string(length)}, {"work-size", "2"}}});
        const auto result = prepared.run();
        EXPECT_EQ(result.reason, pwbench::StopReason::found) << result.error;
        EXPECT_EQ(result.candidate, password);
        EXPECT_EQ(result.checks, 1ULL << length);
    }
    const auto password = fixtures::bytes(std::string(512, 'x'));
    const auto prepared =
        registry.prepare({"md5", "bruteforce", pwbench::Backend::cpu},
                         {fixtures::view(password), {{"alphabet", "x"}, {"length", "512"}}});
    EXPECT_EQ(prepared.run().candidate, password);
}

TEST(BruteforceModulesTest, PreparedExperimentOwnsStateForRepeatedAndConcurrentRuns) {
    pwbench::PreparedExperiment prepared;
    {
        auto registry = ::registry();
        const auto password = fixtures::bytes("ba");
        prepared = registry.prepare(
            {"md5", "bruteforce", pwbench::Backend::cpu},
            {fixtures::view(password), {{"alphabet", "ab"}, {"length", "2"}, {"work-size", "1"}}});
    }
    for (int i = 0; i < 2; ++i) {
        const auto result = prepared.run();
        EXPECT_EQ(result.candidate, fixtures::bytes("ba"));
        EXPECT_EQ(result.checks, 3U);
    }
    auto first = std::async(std::launch::async, [&prepared] { return prepared.run(); });
    auto second = std::async(std::launch::async, [&prepared] { return prepared.run(); });
    for (auto* future : {&first, &second}) {
        const auto result = future->get();
        EXPECT_EQ(result.reason, pwbench::StopReason::found) << result.error;
        EXPECT_EQ(result.candidate, fixtures::bytes("ba"));
        EXPECT_EQ(result.checks, 3U);
    }
}

}
