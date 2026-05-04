# tests/CMakeLists.txt
add_executable(trading_engine_tests
    OrderBookTest.cpp
    MatchingEngineTest.cpp
    PositionEngineTest.cpp
    ConcurrencyTest.cpp
)

target_link_libraries(trading_engine_tests
    PRIVATE trading_lib GTest::gtest_main
)

target_compile_options(trading_engine_tests PRIVATE -Wall -Wextra -Wpedantic)

include(GoogleTest)
gtest_discover_tests(trading_engine_tests)
