#include "registrations.hpp"

#include "pwbench/cpu_module.hpp"
#include "pwbench/modules/argon2id.hpp"
#include "pwbench/modules/bcrypt.hpp"
#include "pwbench/modules/bruteforce.hpp"
#include "pwbench/modules/md5.hpp"
#include "pwbench/modules/pbkdf2_sha256.hpp"
#include "pwbench/modules/sha256.hpp"
#include "pwbench/modules/wordlist.hpp"

#ifdef PWBENCH_ENABLE_CUDA
#include "pwbench/modules/argon2id.cuh"
#include "pwbench/modules/bcrypt.cuh"
#include "pwbench/modules/md5.cuh"
#include "pwbench/modules/pbkdf2_sha256.cuh"
#include "pwbench/modules/sha256.cuh"
#endif

namespace pwbench::app {

Registry make_registry() {
    Registry registry;
    register_cpu<Md5Module, WordlistModule>(registry);
    register_cpu<Md5Module, BruteforceModule>(registry);
    register_cpu<Sha256Module, WordlistModule>(registry);
    register_cpu<Argon2idModule, WordlistModule>(registry);
    register_cpu<Pbkdf2Sha256Module, WordlistModule>(registry);
    register_cpu<BcryptModule, WordlistModule>(registry);
#ifdef PWBENCH_ENABLE_CUDA
    register_cuda<Md5CudaModule, WordlistModule>(registry);
    register_cuda<Md5CudaModule, BruteforceModule>(registry);
    register_cuda<Sha256CudaModule, WordlistModule>(registry);
    register_cuda<Argon2idCudaModule, WordlistModule>(registry);
    register_cuda<Pbkdf2Sha256CudaModule, WordlistModule>(registry);
    register_cuda<BcryptCudaModule, WordlistModule>(registry);
#endif
    return registry;
}

}
