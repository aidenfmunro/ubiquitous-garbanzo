#ifndef PWBENCH_MODULES_BCRYPT_HPP
#define PWBENCH_MODULES_BCRYPT_HPP

#include "pwbench/algorithms/bcrypt.impl.hpp"
#include "pwbench/cpu_module.hpp"

namespace pwbench {

struct BcryptModule {
    using algorithm_type = Bcrypt;
    static constexpr std::string_view id = "bcrypt";
    static constexpr std::size_t poll_interval = 1;

    static std::vector<OptionSpec> options();
    static PreparedAlgorithm<Bcrypt> prepare(CandidateView password, const Parameters& parameters);
};

}

#endif
