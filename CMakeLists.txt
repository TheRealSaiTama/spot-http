cmake_minimum_required(VERSION 3.15)
project(spot-http CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_BUILD_TYPE Release)
add_executable(spot-http
  src/server.cpp
)
target_include_directories(spot-http PRIVATE src)
target_link_libraries(spot-http PRIVATE pthread)
if (CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(spot-http PRIVATE -O3 -march=native -flto -DNDEBUG)
  target_link_options(spot-http PRIVATE -flto)
endif()
