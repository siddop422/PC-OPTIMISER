cmake_minimum_required(VERSION 3.20)
project(PCOptimiser VERSION 0.2.0 LANGUAGES CXX)

if(NOT WIN32)
    message(FATAL_ERROR "PC Optimiser currently targets Windows 10/11.")
endif()

add_executable(PCOptimiser WIN32
    src/main.cpp
)

target_compile_features(PCOptimiser PRIVATE cxx_std_17)
target_compile_definitions(PCOptimiser PRIVATE
    UNICODE
    _UNICODE
    NOMINMAX
    WINVER=0x0A00
    _WIN32_WINNT=0x0A00
)

if(MSVC)
    target_compile_options(PCOptimiser PRIVATE /W4 /permissive- /utf-8 /O1 /Gy /Gw)
    target_link_options(PCOptimiser PRIVATE /OPT:REF /OPT:ICF)
    set_property(TARGET PCOptimiser PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded")
endif()
