#include "pwbench/modules/bcrypt.hpp"

#ifdef PWBENCH_ENABLE_CUDA
#include "pwbench/modules/bcrypt.cuh"
#endif

namespace pwbench {

std::vector<OptionSpec> BcryptModule::options() {
    return {{"cost", "N", "bcrypt benchmark log2 cost (4–31; no matching)",
             std::to_string(Bcrypt::default_cost)}};
}

PreparedAlgorithm<Bcrypt> BcryptModule::prepare(CandidateView password,
                                                const Parameters& parameters) {
    if (password.size != 0 && password.data == nullptr) {
        throw std::invalid_argument("nonempty password has null data");
    }
    constexpr Bcrypt::salt_type salt{'p', 'w', 'b', 'e', 'n', 'c', 'h', '-',
                                     'b', 'c', 'r', 'y', 'p', 't', '!', '!'};
    const auto cost = positive_parameter<unsigned>(parameters, "cost");
    const auto reference =
        password.size == 0
            ? std::string_view{}
            : std::string_view{reinterpret_cast<const char*>(password.data), password.size};
    return {Bcrypt{}, {salt, cost}, Bcrypt::hash(reference, salt, cost)};
}

#ifdef PWBENCH_ENABLE_CUDA
std::vector<OptionSpec> BcryptCudaModule::options() {
    return BcryptModule::options();
}

PreparedCudaAlgorithm<BcryptCuda> BcryptCudaModule::prepare(CandidateView password,
                                                            const Parameters& parameters) {
    auto prepared = BcryptModule::prepare(password, parameters);
    return {BcryptCuda{}, prepared.target, std::move(prepared.target_hash)};
}
#endif

}
