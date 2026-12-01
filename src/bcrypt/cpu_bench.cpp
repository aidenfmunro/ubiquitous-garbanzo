#include "bench_fixture.hpp"

#include <chrono>
#include <iostream>

int main(int argc, char** argv) {
    using pwbench::Bcrypt;
    using Clock = std::chrono::steady_clock;

    if (argc > 2) {
        std::cerr << "Usage: bcrypt_cpu_bench [cost]\n";
        return 2;
    }
    unsigned cost = Bcrypt::default_cost;
    try {
        if (argc == 2) {
            cost = pwbench::detail::bcrypt_bench_cost(argv[1]);
        }
        const auto setting = Bcrypt::make_setting(cost);
        const auto start = Clock::now();
        Bcrypt::hash(pwbench::detail::bcrypt_password, setting);
        const auto elapsed = Clock::now() - start;
        std::cout << "algorithm=bcrypt cost=" << cost << " elapsed_ns="
                  << std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count() << '\n';
    } catch (const std::invalid_argument& error) {
        std::cerr << error.what() << '\n';
        return 2;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
