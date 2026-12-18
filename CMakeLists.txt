cmake_minimum_required(VERSION 3.22)

project(TaCZLeanRETactics LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(TACZLEAN_BUILD_TESTS "Build host-side lean math/state tests" OFF)
set(PRELOADER_ANDROID_ROOT "" CACHE PATH
    "Optional local checkout of the LeviLauncher Android preloader")

set(TACZLEAN_SOURCES
    src/main.cpp
    src/CameraHook.cpp
    src/LeanState.cpp)

if(ANDROID)
    include(FetchContent)

    # LeviLauncher Android v1.7.3 pins this preloader submodule commit.
    # Pinning keeps the native-mod API/build reproducible while allowing the
    # build to obtain the source itself if no local checkout is provided.
    set(TACZLEAN_PRELOADER_COMMIT "cc08b40a31471d3e2dedb267f5f17b28da2b0604")
    if(NOT PRELOADER_ANDROID_ROOT)
        FetchContent_Declare(preloader_android
            GIT_REPOSITORY https://github.com/LiteLDev/preloader-android.git
            GIT_TAG ${TACZLEAN_PRELOADER_COMMIT}
            GIT_SHALLOW FALSE)
        FetchContent_MakeAvailable(preloader_android)
        set(PRELOADER_ANDROID_ROOT "${preloader_android_SOURCE_DIR}")
    elseif(NOT TARGET preloader)
        if(NOT EXISTS "${PRELOADER_ANDROID_ROOT}/CMakeLists.txt")
            message(FATAL_ERROR
                "PRELOADER_ANDROID_ROOT must point to the Levi preloader-android source checkout")
        endif()
        add_subdirectory("${PRELOADER_ANDROID_ROOT}"
                         "${CMAKE_BINARY_DIR}/_preloader_android")
    endif()

    if(NOT TARGET preloader)
        message(FATAL_ERROR "The Levi preloader source did not define target 'preloader'")
    endif()

    find_library(ANDROID_LOG_LIBRARY log REQUIRED)
    find_library(ANDROID_DL_LIBRARY dl REQUIRED)

    add_library(TaCZLeanRE SHARED ${TACZLEAN_SOURCES})
    set_target_properties(TaCZLeanRE PROPERTIES
        OUTPUT_NAME TaczLeanRE
        CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN YES)
    target_include_directories(TaCZLeanRE PRIVATE include src)
    target_compile_options(TaCZLeanRE PRIVATE
        -O2
        -fexceptions
        -fno-rtti
        -fPIC
        -Wall
        -Wextra
        -Wpedantic)
    target_link_options(TaCZLeanRE PRIVATE
        -Wl,-z,max-page-size=16384
        -Wl,-soname,libTaczLeanRE.so)
    target_link_libraries(TaCZLeanRE PRIVATE
        preloader
        ${ANDROID_LOG_LIBRARY}
        ${ANDROID_DL_LIBRARY})
else()
    message(STATUS "Configuring host-only targets; use the Android NDK toolchain for the Levi mod")
    if(TACZLEAN_BUILD_TESTS)
        enable_testing()
        add_executable(lean_math_test
            tests/lean_math_test.cpp
            src/LeanState.cpp)
        target_include_directories(lean_math_test PRIVATE include src)
        target_compile_options(lean_math_test PRIVATE -Wall -Wextra -Wpedantic -UNDEBUG)
        add_test(NAME lean_math_test COMMAND lean_math_test)
    endif()
endif()
