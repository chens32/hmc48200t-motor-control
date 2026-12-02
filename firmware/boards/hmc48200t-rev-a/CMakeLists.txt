add_library(hmc_board_hmc48200t_rev_a STATIC
    src/hmc_hmc48200t_rev_a.c
)

target_link_libraries(hmc_board_hmc48200t_rev_a PUBLIC hmc_common)

target_include_directories(hmc_board_hmc48200t_rev_a
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_features(hmc_board_hmc48200t_rev_a PUBLIC c_std_99)

if(MSVC)
    target_compile_options(hmc_board_hmc48200t_rev_a PRIVATE /W4 /WX)
elseif(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(hmc_board_hmc48200t_rev_a PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()
