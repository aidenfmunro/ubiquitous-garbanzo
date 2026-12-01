#include "pwbench/modules/argon2id.hpp"

#ifdef PWBENCH_ENABLE_CUDA
#include "pwbench/modules/argon2id.cuh"
#endif

#include <limits>
#include <utility>

namespace pwbench {

std::vector<OptionSpec> Argon2idModule::options() {
    constexpr Argon2idParameters defaults;
    return {
        {"memory-kib", "N", "Argon2id memory per hash in KiB", std::to_string(defaults.memory_kib)},
        {"iterations", "N", "Argon2id passes", std::to_string(defaults.iterations)},
        {"lanes", "N", "Argon2id lanes", std::to_string(defaults.lanes)}};
}

PreparedAlgorithm<Argon2id> Argon2idModule::prepare(CandidateView password,
                                                    const Parameters& parameters) {
    constexpr Argon2id::salt_type salt{'p', 'w', 'b', 'e', 'n', 'c', 'h', '-',
                                       'a', 'r', 'g', 'o', 'n', '2', 'i', 'd'};
    const Argon2idParameters costs{positive_parameter<std::uint32_t>(parameters, "memory-kib"),
                                   positive_parameter<std::uint32_t>(parameters, "iterations"),
                                   positive_parameter<std::uint32_t>(parameters, "lanes")};
    const Argon2id algorithm;
    auto prepared = algorithm.make_target(password, salt, costs);
    return {algorithm, std::move(prepared.target), std::move(prepared.encoded)};
}

#ifdef PWBENCH_ENABLE_CUDA
std::vector<OptionSpec> Argon2idCudaModule::options() {
    auto result = Argon2idModule::options();
    result.push_back({"workspace-mib", "N", "Argon2id CUDA workspace budget per run in MiB",
                      std::to_string(Argon2idCuda::default_workspace_mib)});
    return result;
}

PreparedCudaAlgorithm<Argon2idCuda> Argon2idCudaModule::prepare(CandidateView password,
                                                                const Parameters& parameters) {
    const auto mib = positive_parameter<std::size_t>(parameters, "workspace-mib");
    constexpr std::size_t bytes_per_mib = 1024 * 1024;
    if (mib > std::numeric_limits<std::size_t>::max() / bytes_per_mib) {
        throw std::invalid_argument("--workspace-mib is too large");
    }
    auto prepared = Argon2idModule::prepare(password, parameters);
    return {Argon2idCuda{mib * bytes_per_mib}, std::move(prepared.target),
            std::move(prepared.target_hash)};
}
#endif

}
