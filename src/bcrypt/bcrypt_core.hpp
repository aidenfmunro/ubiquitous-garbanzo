#ifndef PWBENCH_BCRYPT_CORE_HPP
#define PWBENCH_BCRYPT_CORE_HPP

#include "blowfish_constants.hpp"
#include "pwbench/algorithms/bcrypt.impl.hpp"

#include <cstddef>
#include <stdexcept>

namespace pwbench::bcrypt_core {
namespace {

using Word = std::uint32_t;
constexpr std::size_t p_words = 18;
constexpr std::size_t state_words = 1042;
constexpr std::size_t checksum_bytes = Bcrypt::digest_type{}.size();
static_assert(sizeof(detail::blowfish_initial_state) == state_words * sizeof(Word));

template <std::size_t Count>
struct Words {
    Word values[Count]{};
};

template <std::size_t Count, class ByteAt>
constexpr Words<Count> cyclic_words(std::size_t bytes, ByteAt byte_at) {
    Words<Count> words;
    for (std::size_t i = 0; i < Count * 4; ++i) {
        auto& word = words.values[i / 4];
        word = (word << 8) | static_cast<std::uint8_t>(byte_at(i % bytes));
    }
    return words;
}

struct Inputs {
    Words<p_words> password;
    Words<p_words> repeated_salt;
    Words<4> salt;
    Words<6> ciphertext;
};

constexpr Inputs inputs(const Bcrypt::salt_type& salt) {
    constexpr std::string_view text = "OrpheanBeholderScryDoubt";
    const auto salt_at = [&](std::size_t i) { return salt[i]; };
    return {{},
            cyclic_words<p_words>(salt.size(), salt_at),
            cyclic_words<4>(salt.size(), salt_at),
            cyclic_words<6>(text.size(), [&](std::size_t i) { return text[i]; })};
}

inline void validate_cost(unsigned cost) {
    if (cost < Bcrypt::min_cost || cost > Bcrypt::max_cost) {
        throw std::invalid_argument("bcrypt cost must be an integer from 4 to 31");
    }
}

#ifdef __CUDACC__
#define PWBENCH_BCRYPT_ROUND __device__
#else
#define PWBENCH_BCRYPT_ROUND inline
#endif

PWBENCH_BCRYPT_ROUND void set_password(Inputs& input, const Byte* password, std::size_t size) {
    std::size_t offset = 0;
    for (auto& word : input.password.values) {
        word = 0;
        for (unsigned byte = 0; byte < 4; ++byte) {
            word <<= 8;
            if (offset == size) {
                offset = 0;
            } else {
                word |= password[offset++];
            }
        }
    }
}

template <unsigned Stride>
PWBENCH_BCRYPT_ROUND Word substitute(const Word* state, Word word) {
    const Word* boxes = state + p_words * Stride;
    return ((boxes[(word >> 24) * Stride] + boxes[(256 + ((word >> 16) & 255U)) * Stride]) ^
            boxes[(512 + ((word >> 8) & 255U)) * Stride]) +
           boxes[(768 + (word & 255U)) * Stride];
}

template <unsigned Stride>
PWBENCH_BCRYPT_ROUND void encrypt(const Word* state, Word& left, Word& right) {
    left ^= state[0];
    for (std::size_t i = 1; i < p_words - 1; i += 2) {
        right ^= substitute<Stride>(state, left) ^ state[i * Stride];
        left ^= substitute<Stride>(state, right) ^ state[(i + 1) * Stride];
    }
    const Word encrypted_left = right ^ state[(p_words - 1) * Stride];
    right = left;
    left = encrypted_left;
}

template <unsigned Stride>
PWBENCH_BCRYPT_ROUND void expand(Word* state, const Words<p_words>& key, const Words<4>& salt) {
    for (std::size_t i = 0; i < p_words; ++i) {
        state[i * Stride] ^= key.values[i];
    }
    Word left = 0;
    Word right = 0;
    for (std::size_t i = 0; i < state_words; i += 2) {
        left ^= salt.values[i % 4];
        right ^= salt.values[(i + 1) % 4];
        encrypt<Stride>(state, left, right);
        state[i * Stride] = left;
        state[(i + 1) * Stride] = right;
    }
}

template <unsigned Stride = 1>
PWBENCH_BCRYPT_ROUND void derive(Word* state, Inputs& input, unsigned cost,
                                 std::uint8_t* checksum) {
    for (std::size_t i = 0; i < state_words; ++i) {
        state[i * Stride] = detail::blowfish_initial_state[i];
    }
    expand<Stride>(state, input.password, input.salt);
    constexpr Words<4> zero_salt{};
    const Word rounds = Word{1} << cost;
    for (Word round = 0; round < rounds; ++round) {
        expand<Stride>(state, input.password, zero_salt);
        expand<Stride>(state, input.repeated_salt, zero_salt);
    }
    for (unsigned round = 0; round < 64; ++round) {
        for (std::size_t i = 0; i < 6; i += 2) {
            encrypt<Stride>(state, input.ciphertext.values[i], input.ciphertext.values[i + 1]);
        }
    }
    for (std::size_t i = 0; i < checksum_bytes; ++i) {
        checksum[i] =
            static_cast<std::uint8_t>(input.ciphertext.values[i / 4] >> (24 - 8 * (i % 4)));
    }
}
PWBENCH_BCRYPT_ROUND Word fold_checksum(const Byte* checksum) {
    Word fold = 0;
    for (std::size_t i = 0; i < checksum_bytes; ++i) {
        fold = (fold * 33U) ^ checksum[i];
    }
    return fold;
}
#undef PWBENCH_BCRYPT_ROUND

template <std::size_t Size>
std::string encode(const std::array<std::uint8_t, Size>& bytes) {
    constexpr std::string_view alphabet =
        "./ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789";
    std::string encoded;
    encoded.reserve((Size * 8 + 5) / 6);
    Word bits = 0;
    unsigned available = 0;
    for (const auto byte : bytes) {
        bits = (bits << 8) | byte;
        available += 8;
        while (available >= 6) {
            available -= 6;
            encoded.push_back(alphabet[(bits >> available) & 63U]);
        }
    }
    if (available != 0) {
        encoded.push_back(alphabet[(bits << (6 - available)) & 63U]);
    }
    return encoded;
}

}
}

#endif
