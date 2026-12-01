#include "pwbench/algorithms/bcrypt.impl.cuh"

#include "bench_fixture.hpp"

#include <chrono>
#include <iostream>

int main(int argc, char** argv) {
    using pwbench::Bcrypt;
    using Clock = std::chrono::steady_clock;

    if (argc > 3 || (argc == 2 && std::string_view(argv[1]) == "--help")) {
        std::cout << "Usage: bcrypt_cuda_bench [cost [device]]\n";
        return argc == 2 ? 0 : 2;
    }
    try {
        const unsigned cost =
            argc >= 2 ? pwbench::detail::bcrypt_bench_cost(argv[1]) : Bcrypt::default_cost;
        int device = 0;
        if (argc == 3) {
            const std::string_view value(argv[2]);
            const auto end = value.data() + value.size();
            const auto parsed = std::from_chars(value.data(), end, device);
            if (parsed.ec != std::errc{} || parsed.ptr != end || device < 0) {
                throw std::invalid_argument("bcrypt device must be a nonnegative integer");
            }
        }

        const auto setting = Bcrypt::make_setting(cost, &pwbench::detail::bcrypt_salt);
        const auto cpu_start = Clock::now();
        const auto cpu_hash = Bcrypt::hash(pwbench::detail::bcrypt_password, setting);
        const auto cpu_time = Clock::now() - cpu_start;

        const auto cuda_start = Clock::now();
        const auto checksum = pwbench::bcrypt_cuda_fixture_checksum(cost, device);
        const auto cuda_time = Clock::now() - cuda_start;

        if (cpu_hash != setting + checksum) {
            std::cerr << "bcrypt CPU and CUDA checksums differ\n";
            return 1;
        }
        std::cout << "algorithm=bcrypt cost=" << cost << " match=true\n"
                  << "cpu_ns="
                  << std::chrono::duration_cast<std::chrono::nanoseconds>(cpu_time).count()
                  << "\ncuda_ns="
                  << std::chrono::duration_cast<std::chrono::nanoseconds>(cuda_time).count()
                  << '\n';
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 2;
    }
}
