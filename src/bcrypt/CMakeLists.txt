add_library(pwbench_bcrypt bcrypt.impl.cpp)
add_library(pwbench::bcrypt ALIAS pwbench_bcrypt)
target_link_libraries(pwbench_bcrypt
    PUBLIC pwbench::core
    PRIVATE pwbench::options
)

if(PWBENCH_ENABLE_CUDA)
    add_library(pwbench_bcrypt_cuda bcrypt.impl.cu)
    add_library(pwbench::bcrypt_cuda ALIAS pwbench_bcrypt_cuda)
    set_target_properties(pwbench_bcrypt_cuda PROPERTIES CUDA_RUNTIME_LIBRARY Shared)
    target_link_libraries(pwbench_bcrypt_cuda
        PUBLIC pwbench::cuda
        PRIVATE pwbench::options
    )
endif()
