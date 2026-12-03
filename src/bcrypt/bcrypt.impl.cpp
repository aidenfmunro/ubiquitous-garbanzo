#include "pwbench/algorithms/bcrypt.impl.hpp"

#include "bcrypt_core.hpp"

namespace pwbench {

std::string Bcrypt::make_setting(unsigned cost, const salt_type& salt) {
    bcrypt_core::validate_cost(cost);
    std::string setting = "$2b$00$";
    setting[4] = static_cast<char>('0' + cost / 10);
    setting[5] = static_cast<char>('0' + cost % 10);
    return setting + bcrypt_core::encode(salt);
}

std::string Bcrypt::hash(std::string_view password, const salt_type& salt, unsigned cost) {
    const auto setting = make_setting(cost, salt);
    auto input = bcrypt_core::inputs(password, salt);
    bcrypt_core::Word state[bcrypt_core::state_words];
    std::array<std::uint8_t, bcrypt_core::checksum_bytes> checksum;
    bcrypt_core::derive(state, input, cost, checksum.data());
    return setting + bcrypt_core::encode(checksum);
}

}
