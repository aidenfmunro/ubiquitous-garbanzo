#ifndef PWBENCH_ALGORITHMS_BCRYPT_IMPL_HPP
#define PWBENCH_ALGORITHMS_BCRYPT_IMPL_HPP

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace pwbench {

class Bcrypt {
public:
    using salt_type = std::array<std::uint8_t, 16>;

    static constexpr unsigned default_cost = 12;
    static constexpr unsigned min_cost = 4;
    static constexpr unsigned max_cost = 31;

    // A null salt selects libxcrypt's system randomness.
    static std::string make_setting(unsigned cost, const salt_type* salt = nullptr);
    static std::string hash(std::string_view password, std::string_view setting);
};

}

#endif
