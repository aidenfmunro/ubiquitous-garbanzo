#ifndef PWBENCH_STRATEGIES_BRUTEFORCE_HPP
#define PWBENCH_STRATEGIES_BRUTEFORCE_HPP

#include "pwbench/types.hpp"

#include <memory>

namespace pwbench {

class BruteforceWork {
public:
    std::optional<CandidateView> next_candidate() {
        if (remaining_ == 0) {
            return std::nullopt;
        }
        if (!first_) {
            for (auto position = digits_.size(); position != 0;) {
                --position;
                const auto digit = static_cast<std::size_t>(digits_[position]) + 1;
                if (digit < alphabet_->size()) {
                    digits_[position] = static_cast<Byte>(digit);
                    candidate_[position] = (*alphabet_)[digit];
                    break;
                }
                digits_[position] = 0;
                candidate_[position] = (*alphabet_)[0];
            }
        }
        first_ = false;
        --remaining_;
        return CandidateView{candidate_.data(), candidate_.size()};
    }

private:
    friend class BruteforceStrategy;
    BruteforceWork(std::shared_ptr<const Candidate> alphabet, std::size_t length,
                   std::uint64_t begin, std::uint64_t count);

    std::shared_ptr<const Candidate> alphabet_;
    Candidate digits_;
    Candidate candidate_;
    std::uint64_t remaining_;
    bool first_{true};
};

class BruteforceStrategy {
public:
    using work_type = BruteforceWork;
    static constexpr std::uint64_t default_work_size = 8192;

    explicit BruteforceStrategy(Candidate alphabet, std::size_t length,
                                std::uint64_t work_size = default_work_size);
    std::optional<work_type> next_work();
    static std::uint64_t candidate_count(const Candidate& alphabet, std::size_t length);

private:
    std::shared_ptr<const Candidate> alphabet_;
    std::size_t length_;
    std::uint64_t work_size_;
    std::uint64_t total_;
    std::uint64_t next_{};
};

}

#endif
