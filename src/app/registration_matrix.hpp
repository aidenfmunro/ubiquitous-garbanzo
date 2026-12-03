#ifndef PWBENCH_APP_REGISTRATION_MATRIX_HPP
#define PWBENCH_APP_REGISTRATION_MATRIX_HPP

#include "pwbench/modules/bruteforce.hpp"
#include "pwbench/modules/wordlist.hpp"
#include "pwbench/registry.hpp"

namespace pwbench::app::detail {

template <class... Modules>
struct ModuleList {};

// clang-format off
using Strategies = ModuleList<
    WordlistModule,
    BruteforceModule
>;
// clang-format on

template <class Algorithm, class... Strategies, class RegisterPair>
void register_strategies(Registry& registry, ModuleList<Strategies...>,
                         const RegisterPair& register_pair) {
    (register_pair.template operator()<Algorithm, Strategies>(registry), ...);
}

template <class... Algorithms, class RegisterPair>
void register_matrix(Registry& registry, ModuleList<Algorithms...>,
                     const RegisterPair& register_pair) {
    (register_strategies<Algorithms>(registry, Strategies{}, register_pair), ...);
}

}

#endif
