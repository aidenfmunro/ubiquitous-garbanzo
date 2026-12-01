#include <crypt.h>

#include <charconv>
#include <chrono>
#include <cstdio>
#include <iostream>
#include <string_view>

int main(int argc, char** argv) {
    unsigned cost = 12;
    if (argc == 2) {
        const std::string_view input(argv[1]);
        const auto end = input.data() + input.size();
        const auto parsed = std::from_chars(input.data(), end, cost);
        if (parsed.ec != std::errc{} || parsed.ptr != end || cost < 4 || cost > 31) {
            std::cerr << "bcrypt cost must be an integer from 4 to 31\n";
            return 2;
        }
    } else if (argc != 1) {
        std::cerr << "Usage: bcrypt_cpu_bench [cost]\n";
        return 2;
    }

    char setting[CRYPT_GENSALT_OUTPUT_SIZE];
    if (!crypt_gensalt_rn("$2b$", cost, nullptr, 0, setting, sizeof(setting))) {
        std::perror("bcrypt salt generation");
        return 1;
    }

    crypt_data state{};
    const auto start = std::chrono::steady_clock::now();
    const char* hash = crypt_r("pwbench-bcrypt", setting, &state);
    const auto elapsed = std::chrono::steady_clock::now() - start;
    if (!hash || hash[0] == '*') {
        std::perror("bcrypt hashing");
        return 1;
    }
    std::cout << "algorithm=bcrypt cost=" << cost << " elapsed_ns="
              << std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count() << '\n';
}
