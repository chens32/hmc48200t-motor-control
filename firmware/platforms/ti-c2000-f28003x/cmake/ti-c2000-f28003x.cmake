# TI C2000 F28003x cross-compilation toolchain.
#
# Supply HMC_TI_CGT_ROOT on the initial CMake invocation. The SDK and
# SysConfig paths are intentionally consumed by the platform CMakeLists, not
# stored here as local absolute paths.

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR TMS320C28x)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
set(CMAKE_TRY_COMPILE_PLATFORM_VARIABLES HMC_TI_CGT_ROOT)

if(NOT DEFINED HMC_TI_CGT_ROOT OR HMC_TI_CGT_ROOT STREQUAL "")
    message(FATAL_ERROR "Set HMC_TI_CGT_ROOT to the TI C2000 CGT installation root.")
endif()

set(_hmc_ti_compiler "${HMC_TI_CGT_ROOT}/bin/cl2000.exe")
if(NOT EXISTS "${_hmc_ti_compiler}")
    message(FATAL_ERROR "TI C2000 compiler was not found: ${_hmc_ti_compiler}")
endif()

set(_hmc_ti_include "${HMC_TI_CGT_ROOT}/include")
if(NOT EXISTS "${_hmc_ti_include}")
    message(FATAL_ERROR "TI C2000 compiler headers were not found: ${_hmc_ti_include}")
endif()

set(CMAKE_C_COMPILER "${_hmc_ti_compiler}" CACHE FILEPATH "TI C2000 C compiler")
set(CMAKE_ASM_COMPILER "${_hmc_ti_compiler}" CACHE FILEPATH "TI C2000 assembler")
set(CMAKE_C_FLAGS_INIT "--abi=eabi --float_support=fpu32 --opt_level=off --include_path=${_hmc_ti_include}")
set(CMAKE_ASM_FLAGS_INIT "--abi=eabi")
set(CMAKE_EXE_LINKER_FLAGS_INIT "--float_support=fpu32")
