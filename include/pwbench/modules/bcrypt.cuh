#ifndef PWBENCH_MODULES_BCRYPT_CUH
#define PWBENCH_MODULES_BCRYPT_CUH

#include "pwbench/algorithms/bcrypt.impl.cuh"
#include "pwbench/cuda_module.hpp"
#include "pwbench/modules/bcrypt.hpp"

namespace pwbench {

struct BcryptCudaModule {
    using algorithm_type = BcryptCuda;
    static constexpr std::string_view id = BcryptModule::id;

    static std::vector<OptionSpec> options();
    static PreparedCudaAlgorithm<BcryptCuda> prepare(CandidateView password,
                                                     const Parameters& parameters);
};

}

#endif
