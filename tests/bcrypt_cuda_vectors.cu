#include "bcrypt_core.hpp"
#include "pwbench/cuda/runtime.hpp"

namespace {

constexpr unsigned vector_count = 4;

template <unsigned Width>
__global__ void hash_known_vectors(pwbench::bcrypt_core::Inputs input, pwbench::Byte* output) {
    using namespace pwbench;
    constexpr Byte binary[]{0x80, 0, 'a', 0xff};
    constexpr Byte text[]{'b', 'c', 'r', 'y', 'p', 't', '-', 'v', 'e', 'c', 't', 'o', 'r'};
    Byte long_password[Bcrypt::max_password_bytes];
    const auto index = blockIdx.x * Width + threadIdx.x;
    switch (index) {
    case 0:
        bcrypt_core::set_password(input, binary, sizeof(binary));
        break;
    case 1:
        bcrypt_core::set_password(input, nullptr, 0);
        break;
    case 2:
        for (auto& byte : long_password) {
            byte = 'A';
        }
        bcrypt_core::set_password(input, long_password, sizeof(long_password));
        break;
    case 3:
        bcrypt_core::set_password(input, text, sizeof(text));
        break;
    }
    __shared__ bcrypt_core::Word state[bcrypt_core::state_words * Width];
    bcrypt_core::derive<Width>(state + threadIdx.x, input, 5,
                               output + index * bcrypt_core::checksum_bytes);
}

}

std::array<std::string, 4> bcrypt_cuda_known_checksums(bool packed) {
    using namespace pwbench;
    constexpr Bcrypt::salt_type salt{0xff, 0x80, 0x00, 0x7f, 0xa5, 0x5a, 0xc3, 0x3c,
                                     0xde, 0xad, 0xbe, 0xef, 0x01, 0x10, 0x80, 0xfe};
    const CudaContext context(0);
    using Digests = std::array<Bcrypt::digest_type, vector_count>;
    CudaBuffer<Byte> output(sizeof(Digests));
    Digests digests;
    try {
        const auto input = bcrypt_core::inputs(salt);
        if (packed) {
            hash_known_vectors<vector_count>
                <<<1, vector_count, 0, context.stream()>>>(input, output.data());
        } else {
            hash_known_vectors<1><<<vector_count, 1, 0, context.stream()>>>(input, output.data());
        }
        check_cuda(cudaGetLastError(), "launch bcrypt vector kernel");
        check_cuda(cudaMemcpyAsync(digests.data(), output.data(), sizeof(digests),
                                   cudaMemcpyDeviceToHost, context.stream()),
                   "read bcrypt vector");
        context.synchronize();
    } catch (...) {
        context.drain();
        throw;
    }
    std::array<std::string, vector_count> encoded;
    for (unsigned i = 0; i < vector_count; ++i) {
        encoded[i] = bcrypt_core::encode(digests[i]);
    }
    return encoded;
}
