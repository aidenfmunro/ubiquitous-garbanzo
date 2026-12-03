#include "pwbench/modules/bcrypt.hpp"

#include "pwbench/detail/bcrypt_fixture.hpp"
#include "pwbench/detail/cpu_run_state.hpp"

#ifdef PWBENCH_ENABLE_CUDA
#include "pwbench/algorithms/bcrypt.impl.cuh"
#endif

#include <algorithm>

namespace pwbench {
namespace {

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
    const auto setting = Bcrypt::make_setting(cost, detail::bcrypt_salt);
    const auto target = Bcrypt::hash(fixture, detail::bcrypt_salt, cost);

    return {target, [hash, cost, setting, target](const RunLimits& limits) {
                detail::CpuRunState state(limits);
                if (!state.validate(1, 1) || state.should_stop()) {
                    return state.finish(0);
                }
                std::uint64_t checks = 0;
                try {
                    const auto digest = hash(cost, setting, [&] { return state.should_stop(); });
                    if (digest) {
                        ++checks;
                        if (*digest != target) {
                            throw std::runtime_error(
                                "bcrypt fixture checksum disagrees with the prepared target");
                        }
                        state.record_match(
                            {reinterpret_cast<const Byte*>(fixture.data()), fixture.size()});
                    }
                } catch (...) {
                    state.record_failure(std::current_exception());
                }
                return state.finish(checks);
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
                     return prepare(request,
                                    [](unsigned cost, const std::string&,
                                       const auto& should_stop) -> std::optional<std::string> {
                                        if (should_stop())
                                            return std::nullopt;
                                        return Bcrypt::hash(fixture, detail::bcrypt_salt, cost);
                                    });
                 });
#ifdef PWBENCH_ENABLE_CUDA
    auto cuda_options = options();
    cuda_options.push_back({"device", "N", "CUDA device index", "0"});
    registry.add({"bcrypt", "fixture", Backend::cuda}, std::move(cuda_options),
                 [](const ExperimentRequest& request) {
                     const auto device = cuda_device(request.parameters);
                     return prepare(
                         request,
                         [device](unsigned cost, const std::string& setting,
                                  const auto& should_stop) -> std::optional<std::string> {
                             const auto checksum =
                                 bcrypt_cuda_fixture_checksum(cost, device, should_stop);
                             if (!checksum)
                                 return std::nullopt;
                             return setting + *checksum;
                         });
                 });
#endif
}

}
