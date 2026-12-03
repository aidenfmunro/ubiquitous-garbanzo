#ifndef PWBENCH_APP_REGISTRATIONS_HPP
#define PWBENCH_APP_REGISTRATIONS_HPP

#include "pwbench/registry.hpp"

namespace pwbench::app {

Registry make_registry();

#ifdef PWBENCH_ENABLE_CUDA
void register_cuda_matrix(Registry& registry);
#endif

}

#endif
