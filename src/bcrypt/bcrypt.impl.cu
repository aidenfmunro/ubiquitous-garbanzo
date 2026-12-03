#include "pwbench/algorithms/bcrypt.impl.cuh"

#include "bcrypt_core.hpp"

#include <algorithm>

namespace pwbench {
namespace {

struct BatchResult {
    static constexpr std::size_t invalid = 0;
    static constexpr std::size_t checksum = 1;
    static constexpr std::size_t size = 2;
};

__global__ void hash_batch(CudaDeviceBatch batch, bcrypt_core::Inputs input, unsigned cost,
                           unsigned* result) {
    const auto begin = batch.offsets[blockIdx.x];
    const auto size = batch.offsets[blockIdx.x + 1] - begin;
    if (size > Bcrypt::max_password_bytes) {
        atomicExch(result + BatchResult::invalid, 1U);
        return;
    }

    __shared__ bcrypt_core::Word state[bcrypt_core::state_words];
    bcrypt_core::set_password(input, batch.bytes + begin, static_cast<std::size_t>(size));
    Byte checksum[bcrypt_core::checksum_bytes];
    bcrypt_core::derive(state, input, cost, checksum);
    // Keep the work observable without exporting individual digests or checking matches.
    atomicXor(result + BatchResult::checksum, bcrypt_core::fold_checksum(checksum));
}

}

BcryptCuda::Session::Session(const target_type& parameters, const CudaContext& context,
                             std::size_t batch_size)
    : parameters_(parameters) {
    bcrypt_core::validate_cost(parameters_.cost);
    if (batch_size == 0) {
        throw std::invalid_argument("bcrypt CUDA batch size must be positive");
    }
    const auto& device = context.properties();
    if (device.maxGridSize[0] <= 0 ||
        device.sharedMemPerBlock < bcrypt_core::state_words * sizeof(bcrypt_core::Word)) {
        throw std::runtime_error("bcrypt CUDA device launch limits are too small");
    }
    batch_size_ = std::min(batch_size, static_cast<std::size_t>(device.maxGridSize[0]));
    result_.reserve(BatchResult::size);
}

void BcryptCuda::Session::launch(CudaDeviceBatch batch, CudaMatch*, cudaStream_t stream) {
    if (batch.count == 0) {
        return;
    }
    if (batch.count > batch_size_) {
        throw std::invalid_argument("bcrypt CUDA batch exceeds session capacity");
    }
    check_cuda(cudaMemsetAsync(result_.data(), 0, BatchResult::size * sizeof(unsigned), stream),
               "reset bcrypt batch result");
    hash_batch<<<static_cast<unsigned>(batch.count), 1, 0, stream>>>(
        batch, bcrypt_core::inputs(parameters_.salt), parameters_.cost, result_.data());
    check_cuda(cudaGetLastError(), "bcrypt batch kernel");
    check_cuda(cudaMemcpyAsync(&invalid_, result_.data() + BatchResult::invalid, sizeof(invalid_),
                               cudaMemcpyDeviceToHost, stream),
               "copy bcrypt length status");
    check_cuda(cudaStreamSynchronize(stream), "synchronize bcrypt batch");
    if (invalid_ != 0) {
        throw std::invalid_argument("bcrypt password exceeds 72 bytes");
    }
}

BcryptCuda::Session BcryptCuda::create_session(const target_type& parameters,
                                               const CudaContext& context,
                                               std::size_t batch_size) const {
    return Session(parameters, context, batch_size);
}

}
