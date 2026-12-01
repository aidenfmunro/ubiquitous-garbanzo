#ifndef PWBENCH_DETAIL_BCRYPT_FIXTURE_HPP
#define PWBENCH_DETAIL_BCRYPT_FIXTURE_HPP

#include "pwbench/algorithms/bcrypt.impl.hpp"

namespace pwbench::detail {

inline constexpr char bcrypt_password[] = "pwbench-bcrypt";
inline constexpr Bcrypt::salt_type bcrypt_salt{'p', 'w', 'b', 'e', 'n', 'c', 'h', '-',
                                               'b', 'c', 'r', 'y', 'p', 't', '!', '!'};

}

#endif
