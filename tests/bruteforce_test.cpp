#include "pwbench/cpu_executor.hpp"
#include "pwbench/strategies/bruteforce.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <limits>
#include <numeric>

namespace {

using pwbench::BruteforceStrategy;
using pwbench::Candidate;

static_assert(pwbench::HostStrategy<BruteforceStrategy>);

Candidate copy(pwbench::CandidateView view) {
    return view.size == 0 ? Candidate{} : Candidate(view.data, view.data + view.size);
}

TEST(BruteforceTest, EnumeratesInAlphabetOrderAcrossWorkBoundaries) {
    const Candidate alphabet{'z', 'a', '9'};
    for (std::size_t length = 0; length <= 5; ++length) {
        std::uint64_t total = 1;
        for (std::size_t i = 0; i < length; ++i) {
            total *= alphabet.size();
        }
        EXPECT_EQ(BruteforceStrategy::candidate_count(alphabet, length), total);
        for (const auto work_size : {1U, 2U, 7U, 1000U}) {
            BruteforceStrategy source(alphabet, length, work_size);
            std::uint64_t index = 0;
            while (auto work = source.next_work()) {
                std::uint64_t count = 0;
                while (const auto candidate = work->next_candidate()) {
                    Candidate expected(length);
                    auto number = index++;
                    for (auto position = length; position != 0;) {
                        expected[--position] = alphabet[number % alphabet.size()];
                        number /= alphabet.size();
                    }
                    EXPECT_EQ(copy(*candidate), expected);
                    ++count;
                }
                EXPECT_GT(count, 0U);
                EXPECT_LE(count, work_size);
                EXPECT_FALSE(work->next_candidate());
            }
            EXPECT_EQ(index, total);
            EXPECT_FALSE(source.next_work());
        }
    }
}

TEST(BruteforceTest, HandlesEveryByteAndCarriesAtBase256) {
    Candidate alphabet(256);
    std::iota(alphabet.begin(), alphabet.end(), 0);
    BruteforceStrategy source(alphabet, 2, 257);
    std::uint64_t index = 0;
    while (auto work = source.next_work()) {
        while (const auto candidate = work->next_candidate()) {
            ASSERT_EQ(candidate->size, 2U);
            EXPECT_EQ(candidate->data[0], index / 256);
            EXPECT_EQ(candidate->data[1], index % 256);
            ++index;
        }
    }
    EXPECT_EQ(index, 65536U);
}

TEST(BruteforceTest, EmitsOneEmptyCandidateOrOneLongSingleSymbolCandidate) {
    for (const auto length : {0U, 1U, 512U}) {
        BruteforceStrategy source({0xff}, length);
        auto work = source.next_work();
        ASSERT_TRUE(work);
        const auto candidate = work->next_candidate();
        ASSERT_TRUE(candidate);
        EXPECT_EQ(copy(*candidate), Candidate(length, 0xff));
        EXPECT_FALSE(work->next_candidate());
        EXPECT_FALSE(source.next_work());
    }
}

TEST(BruteforceTest, WorkOwnsItsAlphabetAndBufferIndependentlyOfSourceAndOtherWork) {
    auto first = [] {
        BruteforceStrategy source({'b', 'a'}, 2, 2);
        return source.next_work();
    }();
    ASSERT_TRUE(first);
    const auto candidate = first->next_candidate();
    ASSERT_TRUE(candidate);
    EXPECT_EQ(copy(*candidate), (Candidate{'b', 'b'}));
    BruteforceStrategy source({'x', 'y'}, 2, 1);
    auto other = source.next_work();
    ASSERT_TRUE(other);
    EXPECT_EQ(copy(*other->next_candidate()), (Candidate{'x', 'x'}));
    other = source.next_work();
    EXPECT_EQ(copy(*other->next_candidate()), (Candidate{'x', 'y'}));
    EXPECT_EQ(copy(*candidate), (Candidate{'b', 'b'}));
    auto moved = std::move(*first);
    EXPECT_EQ(copy(*moved.next_candidate()), (Candidate{'b', 'a'}));
    EXPECT_FALSE(moved.next_candidate());
}

TEST(BruteforceTest, StartsAndFinishesRangesAboveInt64Max) {
    constexpr std::uint64_t total = 12157665459056928801ULL;
    EXPECT_EQ(BruteforceStrategy::candidate_count({'a', 'b', 'c'}, 40), total);
    BruteforceStrategy source({'a', 'b', 'c'}, 40, total - 1);
    auto first = source.next_work();
    ASSERT_TRUE(first);
    EXPECT_EQ(copy(*first->next_candidate()), Candidate(40, 'a'));
    auto last = source.next_work();
    ASSERT_TRUE(last);
    EXPECT_EQ(copy(*last->next_candidate()), Candidate(40, 'c'));
    EXPECT_FALSE(last->next_candidate());
    EXPECT_FALSE(source.next_work());
}

TEST(BruteforceTest, RejectsInvalidAlphabetWorkSizeAndOverflowWithoutTruncation) {
    EXPECT_THROW(BruteforceStrategy({}, 0), std::invalid_argument);
    EXPECT_THROW(BruteforceStrategy({'a', 'a'}, 1), std::invalid_argument);
    EXPECT_THROW(BruteforceStrategy({0, 0}, 1), std::invalid_argument);
    EXPECT_THROW(BruteforceStrategy({'a'}, 1, 0), std::invalid_argument);
    EXPECT_THROW(BruteforceStrategy({'0', '1'}, 64), std::invalid_argument);
    EXPECT_THROW(BruteforceStrategy({'a', 'b', 'c'}, 41), std::invalid_argument);
    EXPECT_THROW(BruteforceStrategy({'x'}, std::numeric_limits<std::size_t>::max()),
                 std::invalid_argument);
    EXPECT_EQ(BruteforceStrategy::candidate_count({'0', '1'}, 63), 1ULL << 63);
    Candidate alphabet(256);
    std::iota(alphabet.begin(), alphabet.end(), 0);
    EXPECT_THROW(BruteforceStrategy(alphabet, 8), std::invalid_argument);
    EXPECT_EQ(BruteforceStrategy::candidate_count(alphabet, 7), 1ULL << 56);
    EXPECT_EQ(BruteforceStrategy::candidate_count({'a'}, 1000000000), 1U);
}

struct Observe {
    using digest_type = bool;
    using target_type = bool;
    std::vector<std::atomic_uint>& seen;

    bool hash(pwbench::CandidateView candidate, bool) const {
        std::size_t index = 0;
        for (std::size_t i = 0; i < candidate.size; ++i) {
            index = index * 10 + candidate.data[i] - '0';
        }
        ++seen.at(index);
        return false;
    }

    bool matches(bool, bool) const {
        return false;
    }
};

TEST(BruteforceTest, ParallelCpuWorkersVisitEveryCandidateExactlyOnce) {
    for (const auto threads : {1U, 4U, 16U}) {
        std::vector<std::atomic_uint> seen(10000);
        BruteforceStrategy source({'0', '1', '2', '3', '4', '5', '6', '7', '8', '9'}, 4, 37);
        const auto result = pwbench::CpuExecutor::run(Observe{seen}, false, source, {},
                                                      {.threads = threads, .poll_interval = 17});
        EXPECT_EQ(result.reason, pwbench::StopReason::exhausted) << result.error;
        EXPECT_EQ(result.checks, seen.size());
        for (const auto& count : seen) {
            EXPECT_EQ(count.load(), 1U);
        }
    }
}

}
