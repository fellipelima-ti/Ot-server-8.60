cmake_minimum_required(VERSION 3.16)
project(aurelith LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

find_package(Threads REQUIRED)
find_package(OpenSSL REQUIRED)
find_package(SQLite3 REQUIRED)
find_package(Boost 1.80 REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(LUA REQUIRED lua5.4)

add_executable(aurelith
  src/main.cpp
  src/crypto.cpp
  src/database.cpp
  src/map.cpp
  src/scripting.cpp
  src/game.cpp
  src/network.cpp
  src/item.cpp
  src/json_impl.cpp
)

target_include_directories(aurelith PRIVATE ${LUA_INCLUDE_DIRS})
target_link_libraries(aurelith PRIVATE
  Threads::Threads OpenSSL::Crypto SQLite::SQLite3 Boost::headers ${LUA_LIBRARIES})
target_compile_options(aurelith PRIVATE -Wall -Wextra)
