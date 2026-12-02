add_library(hmc_common STATIC
    src/hmc_fault.c
    src/hmc_parameters.c
    src/hmc_platform.c
    src/hmc_state_machine.c
    src/hmc_status.c
)

target_include_directories(hmc_common
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_features(hmc_common PUBLIC c_std_99)

if(MSVC)
    target_compile_options(hmc_common PRIVATE /W4 /WX)
elseif(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(hmc_common PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()
