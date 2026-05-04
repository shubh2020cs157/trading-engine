# src/CMakeLists.txt
add_library(trading_lib
    matching/OrderBook.cpp
    matching/MatchingEngine.cpp
    position/PositionEngine.cpp
)

target_include_directories(trading_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(trading_lib PRIVATE Threads::Threads)
target_compile_options(trading_lib PRIVATE -Wall -Wextra -Wpedantic)

add_executable(trading_engine main.cpp)
target_link_libraries(trading_engine PRIVATE trading_lib)
target_compile_options(trading_engine PRIVATE -Wall -Wextra -Wpedantic)
