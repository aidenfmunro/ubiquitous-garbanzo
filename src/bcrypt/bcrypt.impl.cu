#include "pwbench/algorithms/bcrypt.impl.cuh"

#include "bcrypt_core.hpp"
#include "pwbench/cuda/runtime.hpp"
#include "pwbench/detail/bcrypt_fixture.hpp"

namespace pwbench {
namespace {

__global__ void hash_fixture(bcrypt_core::Inputs fixture, unsigned cost, std::uint8_t* checksum) {
    __shared__ bcrypt_core::Word state[bcrypt_core::state_words];
    bcrypt_core::derive(state, fixture, cost, checksum);
}

}

std::optional<std::string> bcrypt_cuda_fixture_checksum(unsigned cost, int device,
                                                        const std::function<bool()>& should_stop) {
    bcrypt_core::validate_cost(cost);
    constexpr auto fixture = bcrypt_core::inputs(detail::bcrypt_password, detail::bcrypt_salt);
    const CudaContext context(device);
    CudaBuffer<std::uint8_t> output(bcrypt_core::checksum_bytes);
    std::array<std::uint8_t, bcrypt_core::checksum_bytes> checksum;
    if (should_stop()) {
        return std::nullopt;
    }
    try {
        hash_fixture<<<1, 1, 0, context.stream()>>>(fixture, cost, output.data());
        check_cuda(cudaGetLastError(), "bcrypt fixture kernel");
        check_cuda(cudaMemcpyAsync(checksum.data(), output.data(), checksum.size(),
                                   cudaMemcpyDeviceToHost, context.stream()),
                   "copy bcrypt checksum");
        context.synchronize();
    } catch (...) {
        context.drain();
        throw;
    }
    return bcrypt_core::encode(checksum);
}

}
