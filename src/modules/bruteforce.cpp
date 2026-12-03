#include "pwbench/modules/bruteforce.hpp"

namespace pwbench {

std::vector<OptionSpec> BruteforceModule::options() {
    return {{"alphabet", "BYTES", "Nonempty alphabet of distinct bytes, in enumeration order",
             std::nullopt},
            {"length", "N", "Fixed candidate length in bytes; zero emits one empty candidate",
             std::nullopt},
            {"work-size", "N", "Maximum candidates per independent host work item",
             std::to_string(BruteforceStrategy::default_work_size)}};
}

BruteforceModule::config_type BruteforceModule::parse(const Parameters& parameters) {
    const auto& text = parameter(parameters, "length");
    std::size_t length{};
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), length);
    if (error != std::errc{} || end != text.data() + text.size()) {
        throw std::invalid_argument("--length must be a nonnegative integer in range");
    }
    const auto& alphabet = parameter(parameters, "alphabet");
    config_type config{{alphabet.begin(), alphabet.end()},
                       length,
                       positive_parameter<std::uint64_t>(parameters, "work-size")};
    BruteforceStrategy::candidate_count(config.alphabet, config.length);
    return config;
}

BruteforceStrategy BruteforceModule::create(const config_type& config) {
    return BruteforceStrategy(config.alphabet, config.length, config.work_size);
}

}
