cmake_minimum_required(VERSION 3.28)

find_program(CPP_COMPILER NAMES clang++ REQUIRED FALSE)
if(CPP_COMPILER)
   set(CMAKE_CXX_COMPILER ${CPP_COMPILER} CACHE FILEPATH "clang++ compiler" FORCE)
   message(STATUS "Using clang++: ${CPP_COMPILER}")
else()
   message(STATUS "clang++ not found, using default CXX compiler")
endif()

find_program(C_COMPILER NAMES clang REQUIRED FALSE)
if(C_COMPILER)
   set(CMAKE_C_COMPILER ${C_COMPILER} CACHE FILEPATH "Epitech C compiler" FORCE)
   message(STATUS "Using Epitech C compiler: ${C_COMPILER}")
else()
   message(STATUS "clang++ not found, using default CXX compiler")
endif()

set(CMAKE_CXX_STANDARD 20)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

project(raytracer VERSION 1.0
        LANGUAGES CXX)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
   set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_INTERPROCEDURAL_OPTIMIZATION TRUE)

set(THREADS_PREFER_PTHREAD_FLAG ON)
find_package(Threads REQUIRED)

add_library(warning_options INTERFACE)

# -march=native builds for this exact CPU: fast here, illegal instruction
# on an older machine. Turn it off to hand the binary to someone else.
option(RAYTRACER_NATIVE_ARCH "Optimise for the building machine's CPU" ON)

target_compile_options(warning_options INTERFACE -Wall -Wextra -Werror
        $<$<CONFIG:Release>:-O3;-fno-math-errno>
        $<$<AND:$<CONFIG:Release>,$<BOOL:${RAYTRACER_NATIVE_ARCH}>>:-march=native>)

add_subdirectory(src)

enable_testing()

add_subdirectory(tests)
