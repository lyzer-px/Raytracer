cmake_minimum_required(VERSION 3.28)

find_program(CPP_COMPILER NAMES clang++ REQUIRED FALSE)
if(CPP_COMPILER)
   set(CMAKE_C_COMPILER ${CPP_COMPILER} CACHE FILEPATH "clang++ compiler" FORCE)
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

target_compile_options(warning_options INTERFACE -Wall -Wextra -Werror
        $<$<CONFIG:Release>:-O3;-march=native;-fno-math-errno>)

add_subdirectory(src)

enable_testing()

add_subdirectory(tests)
