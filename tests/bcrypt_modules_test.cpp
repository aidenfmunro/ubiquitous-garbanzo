#include "pwbench/modules/bcrypt.hpp"

#include <gtest/gtest.h>

#include <future>

namespace {

using namespace pwbench;
using namespace std::chrono_literals;

PreparedExperiment prepare(Backend backend) {
    Registry registry;
    register_bcrypt(registry);
    const std::string password = "pwbench-bcrypt";
    Parameters options{{"cost", "4"}};
    if (backend == Backend::cuda) {
        options.emplace("device", "2147483647");
    }
    return registry.prepare(
        {"bcrypt", "fixture", backend},
        {{reinterpret_cast<const Byte*>(password.data()), password.size()}, options});
}

void check_limits(Backend backend) {
    const auto experiment = prepare(backend);
    for (const auto& [limit, reason] : {std::pair{RunLimits{0, -1ns}, StopReason::error},
                                        std::pair{RunLimits{1, -1ns}, StopReason::error},
                                        std::pair{RunLimits{0, 0ns}, StopReason::check_limit},
                                        std::pair{RunLimits{1, 0ns}, StopReason::time_limit},
                                        std::pair{RunLimits{1, 1ns}, StopReason::time_limit}}) {
        const auto result = experiment.run(limit);
        EXPECT_EQ(result.reason, reason) << result.error;
        EXPECT_EQ(result.checks, 0U);
        EXPECT_FALSE(result.candidate);
        if (reason == StopReason::error) {
            EXPECT_EQ(result.error, "time_limit must not be negative");
        }
    }
}

TEST(BcryptModulesTest, ValidatesLimitsBeforeCpuWork) {
    check_limits(Backend::cpu);
}

#ifdef PWBENCH_ENABLE_CUDA
TEST(BcryptModulesTest, ValidatesLimitsBeforeDeviceAccess) {
    check_limits(Backend::cuda);
}
#endif

TEST(BcryptModulesTest, IndependentConcurrentFixtureRuns) {
    const auto experiment = prepare(Backend::cpu);
    auto first = std::async(std::launch::async, [&] { return experiment.run({1, std::nullopt}); });
    const auto second = experiment.run();
    for (const auto& result : {second, first.get()}) {
        EXPECT_EQ(result.reason, StopReason::found) << result.error;
        EXPECT_EQ(result.checks, 1U);
    }
}

}
