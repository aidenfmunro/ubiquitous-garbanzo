#include "pwbench/algorithms/argon2id.impl.cuh"

#include <algorithm>
#include <limits>
#include <stdexcept>

namespace pwbench {
namespace {

using Word = std::uint64_t;
constexpr unsigned words_per_block = 128;
constexpr unsigned slices = 4;
constexpr unsigned threads_per_lane = 32;
constexpr unsigned argon2id_type = 2;
constexpr unsigned argon2_version = 0x13;
constexpr unsigned prehash_bytes = 64;

struct Block {
    Word words[words_per_block];
};

static_assert(sizeof(Block) == 1024);

struct DeviceTarget {
    Byte salt[16];
    Byte digest[32];
    Argon2idParameters costs;
};

__device__ Word rotate_right(Word value, unsigned bits) {
    return (value >> bits) | (value << (64 - bits));
}

template <class Integer>
__device__ void store_le(Byte* destination, Integer value) {
    for (unsigned i = 0; i < sizeof(Integer); ++i) {
        destination[i] = static_cast<Byte>(value >> (8 * i));
    }
}

struct ByteInput {
    const Byte* data;
    std::size_t size;

    __device__ Byte operator[](std::size_t index) const {
        return data[index];
    }
};

struct PrefixedInput {
    const Byte* data;
    std::size_t size;
    unsigned output_size;

    __device__ Byte operator[](std::size_t index) const {
        return index < 4 ? static_cast<Byte>(output_size >> (8 * index)) : data[index - 4];
    }
};

struct PrehashInput {
    const Byte* password;
    std::size_t password_size;
    const Byte* salt;
    std::uint32_t fields[7];
    std::size_t size;

    __device__ Byte operator[](std::size_t index) const {
        if (index < sizeof(fields)) {
            return static_cast<Byte>(fields[index / 4] >> (8 * (index % 4)));
        }
        index -= sizeof(fields);
        if (index < password_size) {
            return password[index];
        }
        index -= password_size;
        if (index < 4) {
            return index == 0 ? 16 : 0;
        }
        return index < 20 ? salt[index - 4] : 0;
    }
};

__device__ void blake2b_mix(Word& a, Word& b, Word& c, Word& d, Word x, Word y) {
    a += b + x;
    d = rotate_right(d ^ a, 32);
    c += d;
    b = rotate_right(b ^ c, 24);
    a += b + y;
    d = rotate_right(d ^ a, 16);
    c += d;
    b = rotate_right(b ^ c, 63);
}

template <class Input>
__device__ void blake2b(Input input, Byte* output, unsigned output_size) {
    constexpr Word iv[]{
        0x6a09e667f3bcc908, 0xbb67ae8584caa73b, 0x3c6ef372fe94f82b, 0xa54ff53a5f1d36f1,
        0x510e527fade682d1, 0x9b05688c2b3e6c1f, 0x1f83d9abfb41bd6b, 0x5be0cd19137e2179,
    };
    constexpr unsigned schedule[10][16]{
        {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15},
        {14, 10, 4, 8, 9, 15, 13, 6, 1, 12, 0, 2, 11, 7, 5, 3},
        {11, 8, 12, 0, 5, 2, 15, 13, 10, 14, 3, 6, 7, 1, 9, 4},
        {7, 9, 3, 1, 13, 12, 11, 14, 2, 6, 5, 10, 4, 0, 15, 8},
        {9, 0, 5, 7, 2, 4, 10, 15, 14, 1, 11, 12, 6, 8, 3, 13},
        {2, 12, 6, 10, 0, 11, 8, 3, 4, 13, 7, 5, 15, 14, 1, 9},
        {12, 5, 1, 15, 14, 13, 4, 10, 0, 7, 6, 3, 9, 2, 8, 11},
        {13, 11, 7, 14, 12, 1, 3, 9, 5, 0, 15, 4, 8, 6, 2, 10},
        {6, 15, 14, 9, 11, 3, 0, 8, 12, 2, 13, 7, 1, 4, 10, 5},
        {10, 2, 8, 4, 7, 6, 1, 5, 15, 11, 9, 14, 3, 12, 13, 0},
    };
    Word state[8];
    for (unsigned i = 0; i < 8; ++i) {
        state[i] = iv[i];
    }
    state[0] ^= 0x01010000 | output_size;
    std::size_t processed{};
    do {
        Word message[16]{};
        const auto remaining = input.size - processed;
        const auto count = remaining < sizeof(message) ? remaining : sizeof(message);
        for (std::size_t i = 0; i < count; ++i) {
            message[i / 8] |= static_cast<Word>(input[processed + i]) << (8 * (i % 8));
        }
        processed += count;
        Word v[16];
        for (unsigned i = 0; i < 8; ++i) {
            v[i] = state[i];
            v[i + 8] = iv[i];
        }
        v[12] ^= processed;
        if (processed == input.size) {
            v[14] = ~v[14];
        }
        for (unsigned round = 0; round < 12; ++round) {
            const auto& s = schedule[round % 10];
            for (unsigned column = 0; column < 4; ++column) {
                blake2b_mix(v[column], v[4 + column], v[8 + column], v[12 + column],
                            message[s[2 * column]], message[s[2 * column + 1]]);
            }
            for (unsigned column = 0; column < 4; ++column) {
                blake2b_mix(v[column], v[4 + (column + 1) % 4], v[8 + (column + 2) % 4],
                            v[12 + (column + 3) % 4], message[s[8 + 2 * column]],
                            message[s[9 + 2 * column]]);
            }
        }
        for (unsigned i = 0; i < 8; ++i) {
            state[i] ^= v[i] ^ v[i + 8];
        }
    } while (processed != input.size);

    for (unsigned i = 0; i < output_size; ++i) {
        output[i] = static_cast<Byte>(state[i / 8] >> (8 * (i % 8)));
    }
}

// RFC 9106 H': the 1024-byte output length is already part of the seed.
__device__ void initial_block(const Byte* seed, Byte* output) {
    Byte intermediate[64];
    blake2b(ByteInput{seed, 76}, intermediate, 64);
    unsigned remaining = sizeof(Block);
    while (remaining > 64) {
        for (unsigned i = 0; i < 32; ++i) {
            output[i] = intermediate[i];
        }
        output += 32;
        remaining -= 32;
        if (remaining > 64) {
            blake2b(ByteInput{intermediate, 64}, intermediate, 64);
        }
    }
    blake2b(ByteInput{intermediate, 64}, output, remaining);
}

__global__ void validate_lengths(CudaDeviceBatch batch, unsigned* invalid) {
    const auto candidate = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
    if (candidate < batch.count &&
        batch.offsets[candidate + 1] - batch.offsets[candidate] > 0xffffffffULL) {
        atomicExch(invalid, 1U);
    }
}

__global__ void initial_hash(CudaDeviceBatch batch, Byte* hashes, DeviceTarget target) {
    const auto candidate = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
    if (candidate >= batch.count) {
        return;
    }
    const auto begin = batch.offsets[candidate];
    const auto size = batch.offsets[candidate + 1] - begin;
    const PrehashInput input{batch.bytes + begin,
                             size,
                             target.salt,
                             {target.costs.lanes, 32, target.costs.memory_kib,
                              target.costs.iterations, argon2_version, argon2id_type,
                              static_cast<std::uint32_t>(size)},
                             56 + size};
    blake2b(input, hashes + candidate * prehash_bytes, prehash_bytes);
}

__global__ void initialize_lanes(Block* memory, const Byte* hashes, unsigned lanes,
                                 unsigned lane_length) {
    const auto candidate = blockIdx.x / lanes;
    const auto lane = blockIdx.x % lanes;
    const auto lane_start = static_cast<std::size_t>(blockIdx.x) * lane_length;
    Byte seed[76];
    store_le(seed, static_cast<std::uint32_t>(sizeof(Block)));
    for (unsigned i = 0; i < prehash_bytes; ++i) {
        seed[4 + i] = hashes[static_cast<std::size_t>(candidate) * prehash_bytes + i];
    }
    store_le(seed + 68, threadIdx.x);
    store_le(seed + 72, lane);
    initial_block(seed, reinterpret_cast<Byte*>(memory + lane_start + threadIdx.x));
}

__device__ Word blamka(Word a, Word b) {
    return a + b +
           2 * static_cast<Word>(static_cast<std::uint32_t>(a)) * static_cast<std::uint32_t>(b);
}

__device__ void argon2_mix(Word& a, Word& b, Word& c, Word& d) {
    a = blamka(a, b);
    d = rotate_right(d ^ a, 32);
    c = blamka(c, d);
    b = rotate_right(b ^ c, 24);
    a = blamka(a, b);
    d = rotate_right(d ^ a, 16);
    c = blamka(c, d);
    b = rotate_right(b ^ c, 63);
}

__device__ unsigned matrix_word(unsigned line, unsigned element, bool column) {
    // A matrix entry holds two consecutive words.
    return column ? (element / 2) * 16 + 2 * line + element % 2 : 16 * line + element;
}

__device__ void mix_matrix(Word* matrix, bool column, bool diagonal) {
    const auto line = threadIdx.x / 4;
    const auto group = threadIdx.x % 4;
    const auto step = static_cast<unsigned>(diagonal);
    argon2_mix(matrix[matrix_word(line, group, column)],
               matrix[matrix_word(line, 4 + (group + step) % 4, column)],
               matrix[matrix_word(line, 8 + (group + 2 * step) % 4, column)],
               matrix[matrix_word(line, 12 + (group + 3 * step) % 4, column)]);
    __syncthreads();
}

__device__ void compress(Block* output, const Block* left, const Block* right, Word* matrix,
                         bool xor_old) {
    Word feedforward[words_per_block / threads_per_lane];
    for (unsigned i = 0; i < words_per_block / threads_per_lane; ++i) {
        const auto word = threadIdx.x + i * threads_per_lane;
        const auto mixed = (left ? left->words[word] : 0) ^ right->words[word];
        matrix[word] = mixed;
        feedforward[i] = mixed ^ (xor_old ? output->words[word] : 0);
    }
    __syncthreads();

    mix_matrix(matrix, false, false);
    mix_matrix(matrix, false, true);
    mix_matrix(matrix, true, false);
    mix_matrix(matrix, true, true);

    for (unsigned i = 0; i < words_per_block / threads_per_lane; ++i) {
        const auto word = threadIdx.x + i * threads_per_lane;
        output->words[word] = matrix[word] ^ feedforward[i];
    }
    __syncthreads();
}

__global__ void fill_slice(Block* memory, unsigned lanes, unsigned segment_length,
                           unsigned iterations, unsigned pass, unsigned slice) {
    __shared__ Word matrix[words_per_block];
    __shared__ Block address_input;
    __shared__ Block addresses;

    const auto lane = blockIdx.x % lanes;
    const auto lane_length = slices * segment_length;
    memory += static_cast<std::size_t>(blockIdx.x / lanes) * lanes * lane_length;
    const auto slice_start = slice * segment_length;
    const auto segment_start = pass == 0 && slice == 0 ? 2U : 0U;
    const auto lane_start = static_cast<std::size_t>(lane) * lane_length;
    const bool independent = pass == 0 && slice < 2;
    const auto reference_start =
        pass != 0 && slice != slices - 1 ? slice_start + segment_length : 0;

    if (independent) {
        const Word fields[]{pass,       lane,         slice, static_cast<Word>(lanes) * lane_length,
                            iterations, argon2id_type};
        for (unsigned word = threadIdx.x; word < words_per_block; word += blockDim.x) {
            address_input.words[word] = word < 6 ? fields[word] : 0;
        }
        __syncthreads();
    }

    for (unsigned index = segment_start; index < segment_length; ++index) {
        const auto position = slice_start + index;
        const auto previous_position = position == 0 ? lane_length - 1 : position - 1;
        const auto* previous = memory + lane_start + previous_position;

        if (independent && (index == segment_start || index % words_per_block == 0)) {
            if (threadIdx.x == 0) {
                address_input.words[6] = index / words_per_block + 1;
            }
            __syncthreads();
            compress(&addresses, nullptr, &address_input, matrix, false);
            compress(&addresses, nullptr, &addresses, matrix, false);
        }
        const auto random =
            independent ? addresses.words[index % words_per_block] : previous->words[0];
        const auto reference_lane =
            pass == 0 && slice == 0 ? lane : static_cast<unsigned>(random >> 32) % lanes;

        // Other lanes cannot reference the segment currently being written.
        const auto completed = pass == 0 ? slice_start : lane_length - segment_length;
        const auto area = reference_lane == lane ? completed + index - 1 : completed - (index == 0);
        const Word low = static_cast<std::uint32_t>(random);
        const auto scaled = (low * low) >> 32;
        const auto relative = area - 1 - ((area * scaled) >> 32);
        const auto reference_position = (reference_start + relative) % lane_length;
        const auto* reference =
            memory + static_cast<std::size_t>(reference_lane) * lane_length + reference_position;
        compress(memory + lane_start + position, previous, reference, matrix, pass != 0);
    }
}

__global__ void finalize(const Block* memory, CudaMatch* match, DeviceTarget target,
                         unsigned lane_length) {
    __shared__ Block last;
    memory += static_cast<std::size_t>(blockIdx.x) * target.costs.lanes * lane_length;
    Word result{};
    for (unsigned lane = 0; lane < target.costs.lanes; ++lane) {
        const auto end = (static_cast<std::size_t>(lane) + 1) * lane_length - 1;
        result ^= memory[end].words[threadIdx.x];
    }
    last.words[threadIdx.x] = result;
    __syncthreads();
    if (threadIdx.x == 0) {
        Byte digest[32];
        blake2b(PrefixedInput{reinterpret_cast<const Byte*>(&last), sizeof(Block) + 4, 32}, digest,
                32);
        bool equal = true;
        for (unsigned i = 0; i < sizeof(digest); ++i) {
            equal = equal && digest[i] == target.digest[i];
        }
        if (equal) {
            atomicMin(&match->index, static_cast<unsigned long long>(blockIdx.x));
        }
    }
}

}

Argon2idCuda::Session::Session(const target_type& target, const CudaContext& context,
                               std::size_t batch_size, std::size_t workspace_bytes)
    : target_(target) {
    const auto costs = target.parameters;
    if (costs.lanes == 0 || costs.lanes > 0x00ffffff || costs.memory_kib < 8 * costs.lanes ||
        costs.iterations == 0) {
        throw std::invalid_argument("invalid Argon2id costs");
    }
    if (batch_size == 0) {
        throw std::invalid_argument("Argon2id CUDA batch size must be positive");
    }
    if (costs.memory_kib > (std::numeric_limits<std::size_t>::max() - prehash_bytes) / 1024) {
        throw std::length_error("Argon2id CUDA workspace size overflow");
    }
    segment_length_ = costs.memory_kib / (slices * costs.lanes);
    const auto blocks = static_cast<std::size_t>(segment_length_) * slices * costs.lanes;
    const auto bytes_per_candidate = blocks * sizeof(Block) + prehash_bytes;
    if (workspace_bytes < sizeof(unsigned) ||
        (workspace_bytes - sizeof(unsigned)) / bytes_per_candidate == 0) {
        throw std::invalid_argument("Argon2id CUDA workspace is too small for one candidate");
    }
    const auto grid_capacity =
        static_cast<std::size_t>(context.properties().maxGridSize[0]) / costs.lanes;
    if (grid_capacity == 0 || context.properties().maxThreadsPerBlock < words_per_block) {
        throw std::invalid_argument("Argon2id CUDA device launch limits are too small");
    }
    batch_size_ = std::min(
        {batch_size, grid_capacity, (workspace_bytes - sizeof(unsigned)) / bytes_per_candidate});
    matrix_.reserve(batch_size_ * blocks * words_per_block);
    prehash_.reserve(batch_size_ * prehash_bytes);
    invalid_.reserve(1);
}

void Argon2idCuda::Session::launch(CudaDeviceBatch batch, CudaMatch* match, cudaStream_t stream) {
    if (batch.count > batch_size_) {
        throw std::invalid_argument("Argon2id CUDA batch exceeds session capacity");
    }
    if (batch.count == 0) {
        return;
    }
    constexpr unsigned threads = 128;
    const auto groups = static_cast<unsigned>((batch.count + threads - 1) / threads);
    check_cuda(cudaMemsetAsync(invalid_.data(), 0, sizeof(unsigned), stream),
               "cudaMemsetAsync(Argon2id validation)");
    validate_lengths<<<groups, threads, 0, stream>>>(batch, invalid_.data());
    check_cuda(cudaGetLastError(), "Argon2id validate_lengths");
    check_cuda(cudaMemcpyAsync(&invalid_input_, invalid_.data(), sizeof(invalid_input_),
                               cudaMemcpyDeviceToHost, stream),
               "cudaMemcpyAsync(Argon2id validation)");
    check_cuda(cudaStreamSynchronize(stream), "cudaStreamSynchronize(Argon2id validation)");
    if (invalid_input_ != 0) {
        throw std::length_error("Argon2id candidate length exceeds UINT32_MAX");
    }

    DeviceTarget target;
    std::ranges::copy(target_.salt, target.salt);
    std::ranges::copy(target_.digest, target.digest);
    target.costs = target_.parameters;
    const auto lanes = target.costs.lanes;
    const auto lane_length = segment_length_ * slices;
    const auto lane_groups = static_cast<unsigned>(batch.count * lanes);
    auto* memory = reinterpret_cast<Block*>(matrix_.data());
    initial_hash<<<groups, threads, 0, stream>>>(batch, prehash_.data(), target);
    check_cuda(cudaGetLastError(), "Argon2id initial_hash");
    initialize_lanes<<<lane_groups, 2, 0, stream>>>(memory, prehash_.data(), lanes, lane_length);
    check_cuda(cudaGetLastError(), "Argon2id initialize_lanes");
    // Separate launches synchronize slices across every candidate's lanes.
    for (unsigned pass = 0; pass < target.costs.iterations; ++pass) {
        for (unsigned slice = 0; slice < slices; ++slice) {
            fill_slice<<<lane_groups, threads_per_lane, 0, stream>>>(
                memory, lanes, segment_length_, target.costs.iterations, pass, slice);
            check_cuda(cudaGetLastError(), "Argon2id fill_slice");
        }
    }
    finalize<<<static_cast<unsigned>(batch.count), words_per_block, 0, stream>>>(
        memory, match, target, lane_length);
    check_cuda(cudaGetLastError(), "Argon2id finalize");
}

Argon2idCuda::Session Argon2idCuda::create_session(const target_type& target,
                                                   const CudaContext& context,
                                                   std::size_t batch_size) const {
    return Session(target, context, batch_size, workspace_bytes_);
}

}
