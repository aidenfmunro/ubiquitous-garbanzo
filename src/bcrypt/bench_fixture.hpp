#ifndef PWBENCH_BCRYPT_BENCH_FIXTURE_HPP
#define PWBENCH_BCRYPT_BENCH_FIXTURE_HPP

#include "pwbench/algorithms/bcrypt.impl.hpp"

#include <charconv>
#include <stdexcept>

namespace pwbench::detail {

inline constexpr char bcrypt_password[] = "pwbench-bcrypt";
inline constexpr Bcrypt::salt_type bcrypt_salt{'p', 'w', 'b', 'e', 'n', 'c', 'h', '-',
                                               'b', 'c', 'r', 'y', 'p', 't', '!', '!'};

inline unsigned bcrypt_bench_cost(std::string_view input) {
    unsigned cost{};
    const auto end = input.data() + input.size();
    const auto parsed = std::from_chars(input.data(), end, cost);
    if (parsed.ec != std::errc{} || parsed.ptr != end || cost < Bcrypt::min_cost ||
        cost > Bcrypt::max_cost) {
        throw std::invalid_argument("bcrypt cost must be an integer from 4 to 31");
    }
    return cost;
}

}

#endif
