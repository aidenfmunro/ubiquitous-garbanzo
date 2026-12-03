#include "pwbench/modules/bcrypt.hpp"
#include "pwbench/modules/wordlist.hpp"
#include "temp_directory.hpp"

#include <gtest/gtest.h>

#include <chrono>
#include <future>
#include <tuple>

namespace {

using namespace pwbench;
using namespace std::chrono_literals;

PreparedExperiment prepare(const std::filesystem::path& path) {
    Registry registry;
    register_cpu<BcryptModule, WordlistModule>(registry);
    const std::string reference = "reference";
    return registry.prepare({"bcrypt", "wordlist", Backend::cpu},
                            {{reinterpret_cast<const Byte*>(reference.data()), reference.size()},
                             {{"cost", "4"}, {"threads", "2"}, {"wordlist", path.string()}}});
}

TEST(BcryptModulesTest, UsesStandardLimits) {
    TempDirectory directory;
    const auto experiment = prepare(directory.write("inputs.txt", "reference\nbeta\n"));
    for (const auto& [limit, reason, checks] :
         {std::tuple{RunLimits{0, -1ns}, StopReason::error, 0U},
          std::tuple{RunLimits{0, 0ns}, StopReason::check_limit, 0U},
          std::tuple{RunLimits{1, 0ns}, StopReason::time_limit, 0U},
          std::tuple{RunLimits{1, std::nullopt}, StopReason::check_limit, 1U}}) {
        const auto result = experiment.run(limit);
        EXPECT_EQ(result.reason, reason) << result.error;
        EXPECT_EQ(result.checks, checks);
        EXPECT_FALSE(result.candidate);
        if (reason == StopReason::error) {
            EXPECT_EQ(result.error, "time_limit must not be negative");
        }
    }
}

TEST(BcryptModulesTest, ConcurrentRunsCountAllInputsIncludingReference) {
    TempDirectory directory;
    const auto inputs = std::string("\na\0b\n", 5) + std::string(72, 'x') + "\nreference\n";
    const auto experiment = prepare(directory.write("inputs.txt", inputs));
    auto first = std::async(std::launch::async, [&] { return experiment.run(); });
    const auto second = experiment.run();
    for (const auto& result : {second, first.get()}) {
        EXPECT_EQ(result.reason, StopReason::exhausted) << result.error;
        EXPECT_EQ(result.checks, 4U);
        EXPECT_FALSE(result.candidate);
    }
}

}
