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

Bcrypt::digest_type Bcrypt::hash(CandidateView password, const target_type& parameters) const {
    bcrypt_core::validate_cost(parameters.cost);
    if (password.size > max_password_bytes) {
        throw std::invalid_argument("bcrypt password exceeds 72 bytes");
    }
    if (password.size != 0 && password.data == nullptr) {
        throw std::invalid_argument("nonempty password has null data");
    }
    auto input = bcrypt_core::inputs(parameters.salt);
    bcrypt_core::set_password(input, password.data, password.size);
    bcrypt_core::Word state[bcrypt_core::state_words];
    digest_type checksum;
    bcrypt_core::derive(state, input, parameters.cost, checksum.data());
    return checksum;
}

bool Bcrypt::matches(const digest_type& digest, const target_type&) const noexcept {
    [[maybe_unused]] const volatile auto sink = bcrypt_core::fold_checksum(digest.data());
    return false;
}

std::string Bcrypt::hash(std::string_view password, const salt_type& salt, unsigned cost) {
    const auto checksum = Bcrypt{}.hash(
        {reinterpret_cast<const Byte*>(password.data()), password.size()}, {salt, cost});
    return make_setting(cost, salt) + bcrypt_core::encode(checksum);
}

}
