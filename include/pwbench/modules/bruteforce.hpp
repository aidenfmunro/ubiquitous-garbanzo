#ifndef PWBENCH_MODULES_BRUTEFORCE_HPP
#define PWBENCH_MODULES_BRUTEFORCE_HPP

#include "pwbench/registry.hpp"
#include "pwbench/strategies/bruteforce.hpp"

namespace pwbench {

struct BruteforceModule {
    using strategy_type = BruteforceStrategy;
    struct config_type {
        Candidate alphabet;
        std::size_t length;
        std::uint64_t work_size;
    };
    static constexpr std::string_view id = "bruteforce";

    static std::vector<OptionSpec> options();
    static config_type parse(const Parameters& parameters);
    static BruteforceStrategy create(const config_type& config);
};

}

#endif
