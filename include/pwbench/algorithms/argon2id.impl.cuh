#ifndef PWBENCH_ALGORITHMS_ARGON2ID_IMPL_CUH
#define PWBENCH_ALGORITHMS_ARGON2ID_IMPL_CUH

#include "pwbench/algorithms/argon2id.impl.hpp"
#include "pwbench/cuda/contracts.hpp"

namespace pwbench {

class Argon2idCuda {
public:
    using target_type = Argon2id::target_type;
    static constexpr std::size_t default_workspace_mib = 1024;

    explicit Argon2idCuda(std::size_t workspace_bytes = default_workspace_mib * 1024 * 1024)
        : workspace_bytes_(workspace_bytes) {}

    class Session {
    public:
        Session(const target_type& target, const CudaContext& context, std::size_t batch_size,
                std::size_t workspace_bytes);
        std::size_t max_batch_size() const noexcept {
            return batch_size_;
        }
        void launch(CudaDeviceBatch batch, CudaMatch* match, cudaStream_t stream);

    private:
        target_type target_;
        std::size_t batch_size_;
        unsigned segment_length_;
        CudaBuffer<std::uint64_t> matrix_;
        CudaBuffer<Byte> prehash_;
        CudaBuffer<unsigned> invalid_;
        unsigned invalid_input_{};
    };

    using session_type = Session;
    Session create_session(const target_type& target, const CudaContext& context,
                           std::size_t batch_size) const;

private:
    std::size_t workspace_bytes_;
};

static_assert(CudaAlgorithm<Argon2idCuda>);

}

#endif
