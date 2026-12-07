project(sprite_bench LANGUAGES CXX)
add_executable(sprite_bench sprite_bench.cpp)
target_link_libraries(sprite_bench PRIVATE nk)
