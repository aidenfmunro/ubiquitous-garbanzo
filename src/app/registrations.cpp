#include "registrations.hpp"

#include "pwbench/cpu_module.hpp"
#include "pwbench/modules/argon2id.hpp"
#include "pwbench/modules/bcrypt.hpp"
#include "pwbench/modules/md5.hpp"
#include "pwbench/modules/pbkdf2_sha256.hpp"
#include "pwbench/modules/sha256.hpp"
#include "registration_matrix.hpp"

namespace pwbench::app {

Registry make_registry() {
    // clang-format off
    using CpuModules = detail::ModuleList<
        Md5Module,
        Sha256Module,
        Argon2idModule,
        Pbkdf2Sha256Module,
        BcryptModule
    >;
    // clang-format on
    Registry registry;
    detail::register_matrix(
        registry, CpuModules{},
        []<class Algorithm, class Strategy>(Registry& r) { register_cpu<Algorithm, Strategy>(r); });
#ifdef PWBENCH_ENABLE_CUDA
    register_cuda_matrix(registry);
#endif
    return registry;
}

}
