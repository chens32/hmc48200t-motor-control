add_subdirectory(common)
add_subdirectory(boards)
add_subdirectory(platforms)
add_subdirectory(apps)

if(BUILD_TESTING AND HMC_BUILD_HOST_TESTS)
    add_subdirectory(tests)
endif()
