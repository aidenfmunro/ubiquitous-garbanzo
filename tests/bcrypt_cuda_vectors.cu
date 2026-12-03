#include "bcrypt_core.hpp"
#include "pwbench/cuda/runtime.hpp"

namespace {

__global__ void hash_known_vector(pwbench::bcrypt_core::Inputs input, pwbench::Byte* output) {
    using namespace pwbench;
    constexpr Byte password[]{0x80, 0, 'a', 0xff};
    __shared__ bcrypt_core::Word state[bcrypt_core::state_words];
    bcrypt_core::set_password(input, password, sizeof(password));
    bcrypt_core::derive(state, input, 5, output);
}

}

std::string bcrypt_cuda_known_checksum() {
    using namespace pwbench;
    constexpr Bcrypt::salt_type salt{0xff, 0x80, 0x00, 0x7f, 0xa5, 0x5a, 0xc3, 0x3c,
                                     0xde, 0xad, 0xbe, 0xef, 0x01, 0x10, 0x80, 0xfe};
    const CudaContext context(0);
    CudaBuffer<Byte> output(bcrypt_core::checksum_bytes);
    Bcrypt::digest_type digest;
    try {
        hash_known_vector<<<1, 1, 0, context.stream()>>>(bcrypt_core::inputs(salt), output.data());
        check_cuda(cudaGetLastError(), "launch bcrypt vector kernel");
        check_cuda(cudaMemcpyAsync(digest.data(), output.data(), digest.size(),
                                   cudaMemcpyDeviceToHost, context.stream()),
                   "read bcrypt vector");
        context.synchronize();
    } catch (...) {
        context.drain();
        throw;
    }
    return bcrypt_core::encode(digest);
}
