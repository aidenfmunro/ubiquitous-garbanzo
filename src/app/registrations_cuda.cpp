#include "registrations.hpp"

#include "pwbench/cuda_module.hpp"
#include "pwbench/modules/argon2id.cuh"
#include "pwbench/modules/bcrypt.cuh"
#include "pwbench/modules/md5.cuh"
#include "pwbench/modules/pbkdf2_sha256.cuh"
#include "pwbench/modules/sha256.cuh"
#include "registration_matrix.hpp"

namespace pwbench::app {

void register_cuda_matrix(Registry& registry) {
    // clang-format off
    using CudaModules = detail::ModuleList<
        Md5CudaModule,
        Sha256CudaModule,
        Argon2idCudaModule,
        Pbkdf2Sha256CudaModule,
        BcryptCudaModule
    >;
    // clang-format on
    detail::register_matrix(registry, CudaModules{},
                            []<class Algorithm, class Strategy>(Registry& r) {
                                register_cuda<Algorithm, Strategy>(r);
                            });
}

}
