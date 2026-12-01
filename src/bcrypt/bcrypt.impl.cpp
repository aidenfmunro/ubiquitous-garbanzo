#include "pwbench/algorithms/bcrypt.impl.hpp"

#include <crypt.h>

#include <cerrno>
#include <stdexcept>
#include <system_error>

namespace pwbench {

std::string Bcrypt::make_setting(unsigned cost, const salt_type* salt) {
    if (cost < min_cost || cost > max_cost) {
        throw std::invalid_argument("bcrypt cost must be an integer from 4 to 31");
    }
    const auto* entropy = salt ? reinterpret_cast<const char*>(salt->data()) : nullptr;
    char setting[CRYPT_GENSALT_OUTPUT_SIZE];
    if (!crypt_gensalt_rn("$2b$", cost, entropy, salt ? salt->size() : 0, setting,
                          sizeof(setting))) {
        throw std::system_error(errno, std::generic_category(), "bcrypt salt generation");
    }
    return setting;
}

std::string Bcrypt::hash(std::string_view password, std::string_view setting) {
    if (password.size() > 72 || password.find('\0') != password.npos) {
        throw std::invalid_argument("bcrypt password must be at most 72 bytes without NUL");
    }
    if (!setting.starts_with("$2b$") || setting.find('\0') != setting.npos) {
        throw std::invalid_argument("bcrypt setting must use the $2b$ format");
    }

    const std::string phrase(password);
    const std::string salt_setting(setting);
    crypt_data state{};
    const char* hash = crypt_r(phrase.c_str(), salt_setting.c_str(), &state);
    if (!hash || hash[0] == '*') {
        throw std::system_error(errno, std::generic_category(), "bcrypt hashing");
    }
    return hash;
}

}
