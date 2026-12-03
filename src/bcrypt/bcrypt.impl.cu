#include "pwbench/algorithms/bcrypt.impl.cuh"

#include "bcrypt_core.hpp"

#include <algorithm>

namespace pwbench {
namespace {

constexpr unsigned packed_width = 4;
constexpr unsigned min_packed_blocks_per_sm = 4;

struct BatchResult {
    static constexpr std::size_t invalid = 0;
    static constexpr std::size_t checksum = 1;
    static constexpr std::size_t size = 2;
};

template <unsigned Width>
__global__ void hash_batch(CudaDeviceBatch batch, bcrypt_core::Inputs input, unsigned cost,
                           unsigned* result) {
    unsigned index = blockIdx.x;
    if constexpr (Width > 1) {
        index = blockIdx.x * Width + threadIdx.x;
        if (index >= batch.count) {
            return;
        }
    }
    const auto begin = batch.offsets[index];
    const auto size = batch.offsets[index + 1] - begin;
    if (size > Bcrypt::max_password_bytes) {
        atomicExch(result + BatchResult::invalid, 1U);
        return;
    }

    // Interleave private state so each lane addresses a disjoint set of banks.
    __shared__ bcrypt_core::Word state[bcrypt_core::state_words * Width];
    bcrypt_core::set_password(input, batch.bytes + begin, static_cast<std::size_t>(size));
    Byte checksum[bcrypt_core::checksum_bytes];
    bcrypt_core::derive<Width>(state + (Width == 1 ? 0U : threadIdx.x), input, cost, checksum);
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
    if (device.multiProcessorCount > 0 && device.maxThreadsPerBlock >= packed_width &&
        device.sharedMemPerBlock >=
            packed_width * bcrypt_core::state_words * sizeof(bcrypt_core::Word)) {
        // Keep small batches spread across SMs instead of packing them into a few blocks.
        packed_min_count_ = static_cast<std::size_t>(device.multiProcessorCount) *
                            min_packed_blocks_per_sm * packed_width;
    }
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
    const auto input = bcrypt_core::inputs(parameters_.salt);
    if (packed_min_count_ != 0 && batch.count >= packed_min_count_) {
        const auto blocks = (batch.count + packed_width - 1) / packed_width;
        hash_batch<packed_width><<<static_cast<unsigned>(blocks), packed_width, 0, stream>>>(
            batch, input, parameters_.cost, result_.data());
    } else {
        hash_batch<1><<<static_cast<unsigned>(batch.count), 1, 0, stream>>>(
            batch, input, parameters_.cost, result_.data());
    }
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
