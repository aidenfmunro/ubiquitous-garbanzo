#ifndef PWBENCH_ALGORITHMS_BCRYPT_IMPL_CUH
#define PWBENCH_ALGORITHMS_BCRYPT_IMPL_CUH

#include <string>

namespace pwbench {

// Returns the 31-character bcrypt checksum for the built-in benchmark fixture.
std::string bcrypt_cuda_fixture_checksum(unsigned cost, int device = 0);

}

#endif
