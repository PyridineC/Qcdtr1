cmake_minimum_required(VERSION 3.16)

project(Qcdtr1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)


include_directories(
    ${CMAKE_SOURCE_DIR}/depends/Qulacs/include
    ${CMAKE_SOURCE_DIR}/include
)


file(GLOB_RECURSE SOURCES
    "depends/Qulacs/include/*.cpp"
    "src/*.cpp"
)
file(GLOB_RECURSE HEADERS
    "depends/Qulacs/include/*.h"
    "src/impl/*.h"
    "src/*.h"
)
set(PROJECT_SOURCES
        ${HEADERS}
        ${SOURCES}
)
add_library(Qcdtr1 SHARED
  ${PROJECT_SOURCES}
)
target_compile_definitions(Qcdtr1 PRIVATE QCDTR1_LIBRARY)


find_package(OpenMP REQUIRED)
target_link_libraries(Qcdtr1 PRIVATE OpenMP::OpenMP_CXX)
# Clang omp
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    if(APPLE)
        # macOS:
        find_library(OMP_LIB NAMES omp PATHS /opt/homebrew/opt/libomp/lib /usr/local/opt/libomp/lib)
        target_link_libraries(Qcdtr1 PRIVATE ${OMP_LIB})
    else()
        # Linux:
        target_link_libraries(Qcdtr1 PRIVATE omp)
    endif()
endif()


target_compile_options(Qcdtr1 PRIVATE
    $<$<CONFIG:Release>:-O3>
    $<$<CONFIG:Release>:-march=native>
    $<$<CONFIG:Release>:-ffast-math>
)
