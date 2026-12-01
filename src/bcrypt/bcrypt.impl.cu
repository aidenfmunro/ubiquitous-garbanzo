#include "pwbench/algorithms/bcrypt.impl.cuh"

#include "pwbench/detail/bcrypt_fixture.hpp"
#include "blowfish_constants.cuh"
#include "pwbench/cuda/runtime.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace pwbench {
namespace {

using Word = std::uint32_t;
constexpr std::size_t p_words = 18;
constexpr std::size_t state_words = 1042;
constexpr std::size_t checksum_bytes = 23;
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

struct FixtureWords {
    Words<p_words> password;
    Words<p_words> repeated_salt;
    Words<4> salt;
    Words<6> ciphertext;
};

__device__ Word substitute(const Word* state, Word word) {
    const Word* boxes = state + p_words;
    return ((boxes[word >> 24] + boxes[256 + ((word >> 16) & 255U)]) ^
            boxes[512 + ((word >> 8) & 255U)]) +
           boxes[768 + (word & 255U)];
}

__device__ void encrypt(const Word* state, Word& left, Word& right) {
    left ^= state[0];
    for (std::size_t i = 1; i < p_words - 1; i += 2) {
        right ^= substitute(state, left) ^ state[i];
        left ^= substitute(state, right) ^ state[i + 1];
    }
    const Word encrypted_left = right ^ state[p_words - 1];
    right = left;
    left = encrypted_left;
}

__device__ void expand(Word* state, const Words<p_words>& key, const Words<4>& salt) {
    for (std::size_t i = 0; i < p_words; ++i) {
        state[i] ^= key.values[i];
    }
    Word left = 0;
    Word right = 0;
    for (std::size_t i = 0; i < state_words; i += 2) {
        left ^= salt.values[i % 4];
        right ^= salt.values[(i + 1) % 4];
        encrypt(state, left, right);
        state[i] = left;
        state[i + 1] = right;
    }
}

__global__ void hash_fixture(FixtureWords fixture, unsigned cost, std::uint8_t* checksum) {
    __shared__ Word state[state_words];
    for (std::size_t i = 0; i < state_words; ++i) {
        state[i] = detail::blowfish_initial_state[i];
    }

    // EksBlowfishSetup, as specified by Provos and Mazieres.
    // https://www.openbsd.org/papers/bcrypt-paper.pdf
    expand(state, fixture.password, fixture.salt);
    constexpr Words<4> zero_salt{};
    const Word rounds = Word{1} << cost;
    for (Word round = 0; round < rounds; ++round) {
        expand(state, fixture.password, zero_salt);
        expand(state, fixture.repeated_salt, zero_salt);
    }
    for (unsigned round = 0; round < 64; ++round) {
        for (std::size_t i = 0; i < 6; i += 2) {
            encrypt(state, fixture.ciphertext.values[i], fixture.ciphertext.values[i + 1]);
        }
    }
    // The modular bcrypt checksum stores the first 23 ciphertext bytes.
    for (std::size_t i = 0; i < checksum_bytes; ++i) {
        checksum[i] =
            static_cast<std::uint8_t>(fixture.ciphertext.values[i / 4] >> (24 - 8 * (i % 4)));
    }
}

std::string encode_checksum(const std::array<std::uint8_t, checksum_bytes>& checksum) {
    constexpr std::string_view alphabet =
        "./ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789";
    std::string encoded;
    encoded.reserve(31);
    Word bits = 0;
    unsigned available = 0;
    for (const auto byte : checksum) {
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

std::string bcrypt_cuda_fixture_checksum(unsigned cost, int device) {
    if (cost < Bcrypt::min_cost || cost > Bcrypt::max_cost) {
        throw std::invalid_argument("bcrypt cost must be an integer from 4 to 31");
    }
    constexpr auto password_at = [](std::size_t i) { return detail::bcrypt_password[i]; };
    constexpr auto salt_at = [](std::size_t i) { return detail::bcrypt_salt[i]; };
    constexpr std::string_view ciphertext = "OrpheanBeholderScryDoubt";
    constexpr FixtureWords fixture{
        cyclic_words<p_words>(sizeof(detail::bcrypt_password), password_at),
        cyclic_words<p_words>(detail::bcrypt_salt.size(), salt_at),
        cyclic_words<4>(detail::bcrypt_salt.size(), salt_at),
        cyclic_words<6>(ciphertext.size(), [=](std::size_t i) { return ciphertext[i]; }),
    };

    const CudaContext context(device);
    CudaBuffer<std::uint8_t> output(checksum_bytes);
    std::array<std::uint8_t, checksum_bytes> checksum;
    try {
        hash_fixture<<<1, 1, 0, context.stream()>>>(fixture, cost, output.data());
        check_cuda(cudaGetLastError(), "bcrypt fixture kernel");
        check_cuda(cudaMemcpyAsync(checksum.data(), output.data(), checksum.size(),
                                   cudaMemcpyDeviceToHost, context.stream()),
                   "copy bcrypt checksum");
        context.synchronize();
    } catch (...) {
        context.drain();
        throw;
    }
    return encode_checksum(checksum);
}

}
