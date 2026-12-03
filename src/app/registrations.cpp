#include "registrations.hpp"

#include "pwbench/cpu_module.hpp"
#include "pwbench/modules/argon2id.hpp"
#include "pwbench/modules/bcrypt.hpp"
#include "pwbench/modules/bruteforce.hpp"
#include "pwbench/modules/md5.hpp"
#include "pwbench/modules/pbkdf2_sha256.hpp"
#include "pwbench/modules/sha256.hpp"
#include "pwbench/modules/wordlist.hpp"

#include <type_traits>

#ifdef PWBENCH_ENABLE_CUDA
#include "pwbench/modules/argon2id.cuh"
#include "pwbench/modules/bcrypt.cuh"
#include "pwbench/modules/md5.cuh"
#include "pwbench/modules/pbkdf2_sha256.cuh"
#include "pwbench/modules/sha256.cuh"
#else
// Keep one catalog without including CUDA headers in a CPU-only build.
namespace pwbench {
struct Argon2idCudaModule;
struct BcryptCudaModule;
struct Md5CudaModule;
struct Pbkdf2Sha256CudaModule;
struct Sha256CudaModule;
}
#endif

namespace pwbench::app {
namespace {

template <class... Modules>
struct ModuleList {};

template <class CpuModule, class CudaModule = void>
struct AlgorithmBackends {
    template <class... Strategies>
    static void register_with(Registry& registry, ModuleList<Strategies...>) {
        if constexpr (!std::is_void_v<CpuModule>) {
            (register_cpu<CpuModule, Strategies>(registry), ...);
        }
#ifdef PWBENCH_ENABLE_CUDA
        if constexpr (!std::is_void_v<CudaModule>) {
            if constexpr (!std::is_void_v<CpuModule>) {
                static_assert(CpuModule::id == CudaModule::id,
                              "Backends of one algorithm must share the CLI name");
            }
            (register_cuda<CudaModule, Strategies>(registry), ...);
        }
#endif
    }
};

using Algorithms = ModuleList<AlgorithmBackends<Md5Module, Md5CudaModule>,
                              AlgorithmBackends<Sha256Module, Sha256CudaModule>,
                              AlgorithmBackends<Argon2idModule, Argon2idCudaModule>,
                              AlgorithmBackends<Pbkdf2Sha256Module, Pbkdf2Sha256CudaModule>,
                              AlgorithmBackends<BcryptModule, BcryptCudaModule>>;
using Strategies = ModuleList<WordlistModule, BruteforceModule>;

template <class... Algorithms, class... Strategies>
void register_matrix(Registry& registry, ModuleList<Algorithms...>,
                     ModuleList<Strategies...> strategies) {
    (Algorithms::register_with(registry, strategies), ...);
}

}

Registry make_registry() {
    Registry registry;
    register_matrix(registry, Algorithms{}, Strategies{});
    return registry;
}

}
