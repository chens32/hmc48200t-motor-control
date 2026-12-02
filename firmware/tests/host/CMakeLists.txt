add_executable(hmc_common_tests
    test_hmc_common.c
)

target_link_libraries(hmc_common_tests PRIVATE hmc_common)
target_compile_features(hmc_common_tests PRIVATE c_std_99)

if(MSVC)
    target_compile_options(hmc_common_tests PRIVATE /W4 /WX)
elseif(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(hmc_common_tests PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

add_test(NAME hmc_common_tests COMMAND hmc_common_tests)

add_executable(hmc_hmc48200t_rev_a_tests
    test_hmc_hmc48200t_rev_a.c
)

target_link_libraries(hmc_hmc48200t_rev_a_tests PRIVATE hmc_board_hmc48200t_rev_a)
target_compile_features(hmc_hmc48200t_rev_a_tests PRIVATE c_std_99)

if(MSVC)
    target_compile_options(hmc_hmc48200t_rev_a_tests PRIVATE /W4 /WX)
elseif(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(hmc_hmc48200t_rev_a_tests PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

add_test(NAME hmc_hmc48200t_rev_a_tests COMMAND hmc_hmc48200t_rev_a_tests)
