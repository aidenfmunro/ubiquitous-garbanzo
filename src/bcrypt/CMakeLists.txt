find_path(XCRYPT_INCLUDE_DIR crypt.h REQUIRED)
find_library(XCRYPT_LIBRARY crypt REQUIRED)

add_executable(bcrypt_cpu_bench cpu_bench.cpp)
target_include_directories(bcrypt_cpu_bench PRIVATE "${XCRYPT_INCLUDE_DIR}")
target_link_libraries(bcrypt_cpu_bench PRIVATE "${XCRYPT_LIBRARY}" pwbench::options)
