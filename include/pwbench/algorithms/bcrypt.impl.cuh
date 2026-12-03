#ifndef PWBENCH_ALGORITHMS_BCRYPT_IMPL_CUH
#define PWBENCH_ALGORITHMS_BCRYPT_IMPL_CUH

#include <functional>
#include <optional>
#include <string>

namespace pwbench {

// Returns nullopt if the caller stops the fixture before kernel submission.
std::optional<std::string> bcrypt_cuda_fixture_checksum(unsigned cost, int device,
                                                        const std::function<bool()>& should_stop);

}

#endif
