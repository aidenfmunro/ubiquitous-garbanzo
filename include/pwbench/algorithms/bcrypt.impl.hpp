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

    static std::string make_setting(unsigned cost, const salt_type& salt);
    static std::string hash(std::string_view password, const salt_type& salt,
                            unsigned cost = default_cost);
};

}

#endif
