cmake_minimum_required(VERSION 3.20)

project(hmc_motor_control_sdk LANGUAGES C)

include(CTest)

option(HMC_BUILD_HOST_TESTS "Build platform-independent host tests" ON)
option(HMC_BUILD_TI_C2000_F28003X "Build the TI C2000 F28003x pre-silicon target" OFF)

add_subdirectory(firmware)
