#ifndef PWBENCH_ALGORITHMS_BCRYPT_IMPL_HPP
#define PWBENCH_ALGORITHMS_BCRYPT_IMPL_HPP

#include "pwbench/types.hpp"

#include <array>

namespace pwbench {

class Bcrypt {
public:
    using salt_type = std::array<Byte, 16>;
    using digest_type = std::array<Byte, 23>;
    static constexpr std::size_t max_password_bytes = 72;

    static constexpr unsigned default_cost = 12;
    static constexpr unsigned min_cost = 4;
    static constexpr unsigned max_cost = 31;

    struct target_type {
        salt_type salt;
        unsigned cost{default_cost};
    };

    digest_type hash(CandidateView password, const target_type& parameters) const;

    // Benchmark only: the digest is not compared with any target.
    bool matches(const digest_type& digest, const target_type&) const noexcept;

    static std::string make_setting(unsigned cost, const salt_type& salt);
    static std::string hash(std::string_view password, const salt_type& salt,
                            unsigned cost = default_cost);
};

}

#endif
