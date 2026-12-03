#ifndef PWBENCH_MODULES_ARGON2ID_CUH
#define PWBENCH_MODULES_ARGON2ID_CUH

#include "pwbench/algorithms/argon2id.impl.cuh"
#include "pwbench/cuda_module.hpp"
#include "pwbench/modules/argon2id.hpp"

namespace pwbench {

struct Argon2idCudaModule {
    using algorithm_type = Argon2idCuda;
    static constexpr std::string_view id = Argon2idModule::id;

    static std::vector<OptionSpec> options();
    static PreparedCudaAlgorithm<Argon2idCuda> prepare(CandidateView password,
                                                       const Parameters& parameters);
};

}

#endif
