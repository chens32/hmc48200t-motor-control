set(HMC_C2000WARE_ROOT "" CACHE PATH "C2000Ware 26.01 installation root")
set(HMC_SYSCONFIG_CLI "" CACHE FILEPATH "SysConfig 1.28 CLI batch file")
set(
    HMC_C2000WARE_SYSCONFIG_PRODUCT
    "${HMC_C2000WARE_ROOT}/.metadata/sdk.json"
    CACHE FILEPATH
    "C2000Ware SysConfig product metadata"
)

foreach(required_path HMC_C2000WARE_ROOT HMC_TI_CGT_ROOT HMC_SYSCONFIG_CLI)
    if(NOT DEFINED ${required_path} OR "${${required_path}}" STREQUAL "")
        message(FATAL_ERROR "Set ${required_path} for the HMC F28003x target build.")
    endif()
endforeach()

set(HMC_F28003X_DRIVERLIB_INCLUDE "${HMC_C2000WARE_ROOT}/driverlib/f28003x/driverlib")
set(HMC_F28003X_DEVICE_INCLUDE "${HMC_C2000WARE_ROOT}/device_support/f28003x/common/include")
set(HMC_F28003X_HEADERS_INCLUDE "${HMC_C2000WARE_ROOT}/device_support/f28003x/headers/include")
set(HMC_F28003X_DRIVERLIB "${HMC_C2000WARE_ROOT}/driverlib/f28003x/driverlib/ccs/Debug/driverlib.lib")
set(HMC_F28003X_RTS "${HMC_TI_CGT_ROOT}/lib/rts2800_fpu32_eabi.lib")
set(HMC_F28003X_CODESTART "${CMAKE_CURRENT_SOURCE_DIR}/src/hmc_f28003x_codestart.asm")
set(HMC_F28003X_RAM_LINKER "${HMC_C2000WARE_ROOT}/device_support/f28003x/common/cmd/28003x_generic_ram_lnk.cmd")
set(HMC_F28003X_FLASH_LINKER "${HMC_C2000WARE_ROOT}/device_support/f28003x/common/cmd/28003x_generic_flash_lnk.cmd")
set(HMC_F28003X_TARGET_DEVICE "TMS320F280039C")
set(
    HMC_F28003X_TARGET_CONFIG
    "${HMC_C2000WARE_ROOT}/device_support/f28003x/common/targetConfigs/${HMC_F28003X_TARGET_DEVICE}.ccxml"
)

foreach(required_file
    HMC_F28003X_DRIVERLIB_INCLUDE
    HMC_F28003X_DEVICE_INCLUDE
    HMC_F28003X_HEADERS_INCLUDE
    HMC_F28003X_DRIVERLIB
    HMC_F28003X_RTS
    HMC_F28003X_CODESTART
    HMC_F28003X_RAM_LINKER
    HMC_F28003X_FLASH_LINKER
    HMC_F28003X_TARGET_CONFIG
    HMC_C2000WARE_SYSCONFIG_PRODUCT
    HMC_SYSCONFIG_CLI)
    if(NOT EXISTS "${${required_file}}")
        message(FATAL_ERROR "Required F28003x build input was not found: ${${required_file}}")
    endif()
endforeach()

file(READ "${HMC_C2000WARE_SYSCONFIG_PRODUCT}" HMC_F28003X_C2000WARE_METADATA)
string(JSON HMC_F28003X_C2000WARE_VERSION GET "${HMC_F28003X_C2000WARE_METADATA}" version)
if(NOT HMC_F28003X_C2000WARE_VERSION STREQUAL "26.01.00.00")
    message(FATAL_ERROR
        "HMC F28003x target requires C2000Ware 26.01.00.00; found ${HMC_F28003X_C2000WARE_VERSION}.")
endif()

if(NOT CMAKE_C_COMPILER_VERSION VERSION_EQUAL "25.11.1")
    message(FATAL_ERROR
        "HMC F28003x target requires TI C2000 CGT 25.11.1.LTS; found ${CMAKE_C_COMPILER_VERSION}.")
endif()

if(WIN32)
    execute_process(
        COMMAND cmd /c "${HMC_SYSCONFIG_CLI}" --version
        RESULT_VARIABLE HMC_F28003X_SYSCONFIG_RESULT
        OUTPUT_VARIABLE HMC_F28003X_SYSCONFIG_VERSION_OUTPUT
        ERROR_VARIABLE HMC_F28003X_SYSCONFIG_ERROR_OUTPUT
        OUTPUT_STRIP_TRAILING_WHITESPACE
    )
else()
    execute_process(
        COMMAND "${HMC_SYSCONFIG_CLI}" --version
        RESULT_VARIABLE HMC_F28003X_SYSCONFIG_RESULT
        OUTPUT_VARIABLE HMC_F28003X_SYSCONFIG_VERSION_OUTPUT
        ERROR_VARIABLE HMC_F28003X_SYSCONFIG_ERROR_OUTPUT
        OUTPUT_STRIP_TRAILING_WHITESPACE
    )
endif()

if((NOT HMC_F28003X_SYSCONFIG_RESULT EQUAL 0) OR
   (NOT HMC_F28003X_SYSCONFIG_VERSION_OUTPUT MATCHES "^1\\.28\\."))
    message(FATAL_ERROR
        "HMC F28003x target requires SysConfig 1.28.x; got '${HMC_F28003X_SYSCONFIG_VERSION_OUTPUT}${HMC_F28003X_SYSCONFIG_ERROR_OUTPUT}'.")
endif()

set(HMC_F28003X_SYSCONFIG_OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated/syscfg")
set(HMC_F28003X_SYSCONFIG_STAMP "${HMC_F28003X_SYSCONFIG_OUTPUT}/hmc_f28003x.syscfg.stamp")
set(HMC_F28003X_SYSCONFIG_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/hmc_f28003x_minimal.syscfg")
set(HMC_F28003X_ARTIFACT_VERIFIER
    "${CMAKE_SOURCE_DIR}/tools/verify_f28003x_pre_silicon_artifacts.py")

if(NOT EXISTS "${HMC_F28003X_ARTIFACT_VERIFIER}")
    message(FATAL_ERROR "Missing F28003x pre-silicon artifact verifier: ${HMC_F28003X_ARTIFACT_VERIFIER}")
endif()

find_package(Python3 COMPONENTS Interpreter REQUIRED)

add_custom_command(
    OUTPUT "${HMC_F28003X_SYSCONFIG_STAMP}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${HMC_F28003X_SYSCONFIG_OUTPUT}"
    COMMAND "${HMC_SYSCONFIG_CLI}"
        --script "${HMC_F28003X_SYSCONFIG_SOURCE}"
        --product "${HMC_C2000WARE_SYSCONFIG_PRODUCT}"
        --device F28003x
        --package 100PZ
        --part F28003x_100PZ
        --context system
        --output "${HMC_F28003X_SYSCONFIG_OUTPUT}"
    COMMAND "${CMAKE_COMMAND}" -E touch "${HMC_F28003X_SYSCONFIG_STAMP}"
    DEPENDS "${HMC_F28003X_SYSCONFIG_SOURCE}"
    COMMENT "Generating minimal F28003x SysConfig output"
    VERBATIM
)

add_custom_target(hmc_f28003x_syscfg ALL DEPENDS "${HMC_F28003X_SYSCONFIG_STAMP}")

enable_language(ASM)

# Keep the smoke image free of unreachable ARM/RUN logic from the common layer.
target_compile_options(hmc_common PRIVATE --gen_func_subsections=on)

add_library(hmc_platform_ti_c2000_f28003x STATIC
    src/hmc_f28003x_platform.c
)

target_link_libraries(hmc_platform_ti_c2000_f28003x PUBLIC hmc_common)
target_include_directories(hmc_platform_ti_c2000_f28003x
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE
        ${HMC_F28003X_DRIVERLIB_INCLUDE}
        ${HMC_F28003X_DEVICE_INCLUDE}
        ${HMC_F28003X_HEADERS_INCLUDE}
)
target_compile_features(hmc_platform_ti_c2000_f28003x PUBLIC c_std_99)
target_compile_options(hmc_platform_ti_c2000_f28003x PRIVATE
    --diag_warning=225
    --diag_suppress=10063
)

set(HMC_F28003X_ARTIFACT_DIR "${CMAKE_BINARY_DIR}/artifacts")

function(hmc_add_f28003x_smoke_variant target_name linker_command_file)
    add_executable(${target_name}
        "${CMAKE_SOURCE_DIR}/firmware/apps/hmc48200t-pre-silicon-smoke/src/main.c"
        "${HMC_F28003X_CODESTART}"
    )
    add_dependencies(${target_name} hmc_f28003x_syscfg)
    target_link_libraries(${target_name} PRIVATE
        hmc_platform_ti_c2000_f28003x
        hmc_board_hmc48200t_rev_a
        "${HMC_F28003X_DRIVERLIB}"
        "${HMC_F28003X_RTS}"
    )
    target_include_directories(${target_name} PRIVATE
        ${HMC_F28003X_DRIVERLIB_INCLUDE}
        ${HMC_F28003X_DEVICE_INCLUDE}
        ${HMC_F28003X_HEADERS_INCLUDE}
    )
    target_compile_features(${target_name} PRIVATE c_std_99)
    target_compile_options(${target_name} PRIVATE
        --diag_warning=225
        --diag_suppress=10063
    )
    target_link_options(${target_name} PRIVATE
        --entry_point=code_start
        --unused_section_elimination=on
        --stack_size=0x200
        --heap_size=0x100
        --map_file=${HMC_F28003X_ARTIFACT_DIR}/${target_name}.map
        "${linker_command_file}"
    )
    set_target_properties(${target_name} PROPERTIES
        OUTPUT_NAME ${target_name}
        SUFFIX ".elf"
        RUNTIME_OUTPUT_DIRECTORY "${HMC_F28003X_ARTIFACT_DIR}"
    )
    add_custom_command(
        TARGET ${target_name}
        POST_BUILD
        COMMAND "${Python3_EXECUTABLE}" "${HMC_F28003X_ARTIFACT_VERIFIER}"
            --syscfg-dir "${HMC_F28003X_SYSCONFIG_OUTPUT}"
            --map-file "${HMC_F28003X_ARTIFACT_DIR}/${target_name}.map"
        COMMENT "Verifying F28003x output-disabled SysConfig and target map"
        VERBATIM
    )
endfunction()

hmc_add_f28003x_smoke_variant(hmc_hmc48200t_smoke_ram "${HMC_F28003X_RAM_LINKER}")
hmc_add_f28003x_smoke_variant(hmc_hmc48200t_smoke_flash "${HMC_F28003X_FLASH_LINKER}")
target_compile_definitions(hmc_hmc48200t_smoke_flash PRIVATE _FLASH)
