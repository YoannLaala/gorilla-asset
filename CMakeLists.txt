cmake_minimum_required(VERSION 3.23)
project(gorilla-asset LANGUAGES C CXX)

option(GORILLA_ASSET_TOOLS "Build source asset importers" "${PROJECT_IS_TOP_LEVEL}")

add_library(gorilla-asset src/asset_manager.cpp src/mesh_data.cpp src/texture_data.cpp)
target_compile_features(gorilla-asset PUBLIC cxx_std_20)
target_include_directories(gorilla-asset PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")

if(GORILLA_ASSET_TOOLS)
    include(FetchContent)
    FetchContent_Declare(cgltf
        URL https://codeload.github.com/jkuhlmann/cgltf/tar.gz/bbeb5b0b070ddacddac6852fb72143eb68454937
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
    FetchContent_Declare(stb
        URL https://codeload.github.com/nothings/stb/tar.gz/21866938dc8288aec83f31bb02e655a0d3847cd7
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
    FetchContent_MakeAvailable(cgltf stb)

    add_library(gorilla-asset-tools tools/cookers/glb.cpp tools/cookers/recipes.cpp tools/cookers/texture.cpp)
    target_link_libraries(gorilla-asset-tools PUBLIC gorilla-asset)
    target_include_directories(gorilla-asset-tools
        PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/tools"
    )
    target_include_directories(gorilla-asset-tools SYSTEM PRIVATE "${cgltf_SOURCE_DIR}" "${stb_SOURCE_DIR}")
endif()

if(PROJECT_IS_TOP_LEVEL)
    enable_testing()
    set(TEST_TARGET unit-tests)
else()
    set(TEST_TARGET gorilla-asset-unit-tests)
endif()

add_executable(${TEST_TARGET} EXCLUDE_FROM_ALL tests/unit_tests.cpp)
target_link_libraries(${TEST_TARGET} PRIVATE gorilla-asset)
add_test(NAME asset.package COMMAND ${TEST_TARGET} package)
add_test(NAME asset.live COMMAND ${TEST_TARGET} live)
add_test(NAME asset.mesh COMMAND ${TEST_TARGET} mesh)
