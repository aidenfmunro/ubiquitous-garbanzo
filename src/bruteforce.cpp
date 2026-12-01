#include "pwbench/strategies/bruteforce.hpp"

#include <algorithm>
#include <array>
#include <limits>
#include <stdexcept>
#include <utility>

namespace pwbench {
namespace {

std::uint64_t multiply(std::uint64_t left, std::uint64_t right) {
    if (left > std::numeric_limits<std::uint64_t>::max() / right) {
        throw std::invalid_argument("bruteforce candidate space exceeds UINT64_MAX");
    }
    return left * right;
}

}

std::uint64_t BruteforceStrategy::candidate_count(const Candidate& alphabet, std::size_t length) {
    if (alphabet.empty()) {
        throw std::invalid_argument("bruteforce alphabet must not be empty");
    }
    std::array<bool, 256> seen{};
    for (const auto byte : alphabet) {
        if (seen[byte]) {
            throw std::invalid_argument("bruteforce alphabet contains duplicate bytes");
        }
        seen[byte] = true;
    }
    if (length > Candidate{}.max_size()) {
        throw std::invalid_argument("bruteforce length exceeds candidate capacity");
    }
    std::uint64_t count = 1;
    std::uint64_t factor = alphabet.size();
    while (length != 0) {
        if ((length & 1) != 0) {
            count = multiply(count, factor);
        }
        length >>= 1;
        if (length != 0) {
            factor = multiply(factor, factor);
        }
    }
    return count;
}

BruteforceStrategy::BruteforceStrategy(Candidate alphabet, std::size_t length,
                                       std::uint64_t work_size)
    : alphabet_(std::make_shared<const Candidate>(std::move(alphabet))), length_(length),
      work_size_(work_size), total_(candidate_count(*alphabet_, length)) {
    if (work_size == 0) {
        throw std::invalid_argument("bruteforce work size must be positive");
    }
}

std::optional<BruteforceStrategy::work_type> BruteforceStrategy::next_work() {
    if (next_ == total_) {
        return std::nullopt;
    }
    const auto count = std::min(work_size_, total_ - next_);
    work_type work(alphabet_, length_, next_, count);
    next_ += count;
    return work;
}

BruteforceWork::BruteforceWork(std::shared_ptr<const Candidate> alphabet, std::size_t length,
                               std::uint64_t begin, std::uint64_t count)
    : alphabet_(std::move(alphabet)), digits_(length), candidate_(length), remaining_(count) {
    for (auto position = length; position != 0;) {
        --position;
        const auto digit = begin % alphabet_->size();
        begin /= alphabet_->size();
        digits_[position] = static_cast<Byte>(digit);
        candidate_[position] = (*alphabet_)[digit];
    }
}

}
