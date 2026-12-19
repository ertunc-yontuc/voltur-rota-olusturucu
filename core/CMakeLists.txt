cmake_minimum_required(VERSION 3.16)
project(scooter_planner C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
  set(CMAKE_C_FLAGS_RELEASE "-O2")
  add_compile_options(-Wall -Wextra -Wno-unused-parameter)
endif()

file(GLOB SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/*.c)
add_executable(scooter ${SOURCES})
target_include_directories(scooter PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

target_compile_definitions(scooter PRIVATE MAP_FILE="${CMAKE_CURRENT_SOURCE_DIR}/data/ankara.bin")

if(WIN32)
  target_link_libraries(scooter PRIVATE psapi)
  # MinGW: büyük özyineleme (DFS, Hirschberg vb.) için 64 MB yığın
  if(MINGW)
    target_link_options(scooter PRIVATE -Wl,--stack,67108864 -static)
  endif()
else()
  target_link_libraries(scooter PRIVATE m)
endif()
