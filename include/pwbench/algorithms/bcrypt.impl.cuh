#ifndef PWBENCH_ALGORITHMS_BCRYPT_IMPL_CUH
#define PWBENCH_ALGORITHMS_BCRYPT_IMPL_CUH

#include "pwbench/algorithms/bcrypt.impl.hpp"
#include "pwbench/cuda/contracts.hpp"

namespace pwbench {

class BcryptCuda {
public:
    using target_type = Bcrypt::target_type;

    class Session {
    public:
        Session(const target_type& parameters, const CudaContext& context, std::size_t batch_size);

        std::size_t max_batch_size() const noexcept {
            return batch_size_;
        }
        void launch(CudaDeviceBatch batch, CudaMatch*, cudaStream_t stream);

    private:
        target_type parameters_;
        std::size_t batch_size_{};
        std::size_t packed_min_count_{};
        CudaBuffer<unsigned> result_;
        unsigned invalid_{};
    };

    using session_type = Session;
    Session create_session(const target_type& parameters, const CudaContext& context,
                           std::size_t batch_size) const;
};

static_assert(CudaAlgorithm<BcryptCuda>);

}

#endif
