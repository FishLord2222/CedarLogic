cmake_minimum_required(VERSION 3.21)
project(CedarLogic VERSION 4.0.0 LANGUAGES C CXX)

option(BUILD_TESTING "Build the test suites" ON)
option(ENABLE_SANITIZERS "Instrument tests with ASan/UBSan" OFF)
if(BUILD_TESTING)
    enable_testing()
endif()

# Qt Quick is the sole desktop frontend. Circuit, routing and simulation code
# is shared with the headless libraries and keeps its original behavior.
add_subdirectory(qt)
