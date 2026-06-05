cmake_minimum_required(VERSION 3.16)

project(qrgen VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(QRGEN_COMMON_SOURCES
    src/qr_generator.cpp
    src/bmp_writer.cpp
)

add_executable(qrgen
    src/main.cpp
    src/cli.cpp
    ${QRGEN_COMMON_SOURCES}
)

target_include_directories(qrgen PRIVATE
    include
    src
)

include(CTest)

if(BUILD_TESTING)
    add_executable(qrgen_tests
        tests/main.cpp
        tests/qr_module_tests.cpp
        tests/bmp_module_tests.cpp
        tests/cli_module_tests.cpp
        src/cli.cpp
        ${QRGEN_COMMON_SOURCES}
    )

    target_include_directories(qrgen_tests PRIVATE
        include
        src
    )

    add_test(NAME qrgen_tests COMMAND qrgen_tests)
endif()
