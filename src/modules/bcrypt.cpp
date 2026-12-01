#include "pwbench/modules/bcrypt.hpp"

#include "pwbench/detail/bcrypt_fixture.hpp"

#ifdef PWBENCH_ENABLE_CUDA
#include "pwbench/algorithms/bcrypt.impl.cuh"
#endif

#include <algorithm>

namespace pwbench {
namespace {

using Clock = std::chrono::steady_clock;
constexpr std::string_view fixture = detail::bcrypt_password;

std::vector<OptionSpec> options() {
    return {{"cost", "N", "bcrypt log2 cost (4–31)", std::to_string(Bcrypt::default_cost)}};
}

template <class Hash>
PreparedExperiment prepare(const ExperimentRequest& request, Hash hash) {
    if (request.password.size != fixture.size() ||
        !std::equal(fixture.begin(), fixture.end(), request.password.data)) {
        throw std::invalid_argument("the bcrypt fixture requires --password pwbench-bcrypt");
    }
    const auto cost = positive_parameter<unsigned>(request.parameters, "cost");
    const auto setting = Bcrypt::make_setting(cost, &detail::bcrypt_salt);
    const auto target = Bcrypt::hash(fixture, setting);

    return {target, [hash, cost, setting, target](const RunLimits& limits) {
                RunResult result;
                if (limits.max_checks == 0) {
                    result.reason = StopReason::check_limit;
                    return result;
                }
                if (limits.time_limit && *limits.time_limit <= std::chrono::nanoseconds::zero()) {
                    result.reason = StopReason::time_limit;
                    return result;
                }
                const auto start = Clock::now();
                try {
                    const auto digest = hash(cost, setting);
                    result.checks = 1;
                    if (digest == target) {
                        result.reason = StopReason::found;
                        result.candidate.emplace(fixture.begin(), fixture.end());
                    } else {
                        result.reason = StopReason::error;
                        result.error = "bcrypt fixture checksum disagrees with libxcrypt";
                    }
                } catch (const std::exception& error) {
                    result.reason = StopReason::error;
                    result.error = error.what();
                }
                result.elapsed = Clock::now() - start;
                return result;
            }};
}

#ifdef PWBENCH_ENABLE_CUDA
int cuda_device(const Parameters& parameters) {
    const auto& value = parameter(parameters, "device");
    int device{};
    const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), device);
    if (error != std::errc{} || end != value.data() + value.size() || device < 0) {
        throw std::invalid_argument("--device must be a nonnegative integer in range");
    }
    return device;
}
#endif

}

void register_bcrypt(Registry& registry) {
    registry.add({"bcrypt", "fixture", Backend::cpu}, options(),
                 [](const ExperimentRequest& request) {
                     return prepare(request, [](unsigned, const std::string& setting) {
                         return Bcrypt::hash(fixture, setting);
                     });
                 });
#ifdef PWBENCH_ENABLE_CUDA
    auto cuda_options = options();
    cuda_options.push_back({"device", "N", "CUDA device index", "0"});
    registry.add({"bcrypt", "fixture", Backend::cuda}, std::move(cuda_options),
                 [](const ExperimentRequest& request) {
                     const auto device = cuda_device(request.parameters);
                     return prepare(request, [device](unsigned cost, const std::string& setting) {
                         return setting + bcrypt_cuda_fixture_checksum(cost, device);
                     });
                 });
#endif
}

}
