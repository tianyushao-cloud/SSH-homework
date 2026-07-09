cmake_minimum_required(VERSION 3.24)
project(ssh_guardian VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(libssh CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)
find_package(httplib CONFIG QUIET)
if(NOT httplib_FOUND)
  include(FetchContent)
  FetchContent_Declare(
    cpp_httplib
    GIT_REPOSITORY https://github.com/yhirose/cpp-httplib.git
    GIT_TAG v0.36.0
    GIT_SHALLOW TRUE
  )
  set(HTTPLIB_REQUIRE_OPENSSL OFF CACHE BOOL "" FORCE)
  set(HTTPLIB_USE_OPENSSL_IF_AVAILABLE OFF CACHE BOOL "" FORCE)
  set(HTTPLIB_USE_ZLIB_IF_AVAILABLE OFF CACHE BOOL "" FORCE)
  set(HTTPLIB_USE_BROTLI_IF_AVAILABLE OFF CACHE BOOL "" FORCE)
  set(HTTPLIB_USE_ZSTD_IF_AVAILABLE OFF CACHE BOOL "" FORCE)
  set(HTTPLIB_USE_NON_BLOCKING_GETADDRINFO OFF CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(cpp_httplib)
endif()

add_library(guardian_core
    src/config.cpp
    src/rule_engine.cpp
    src/command_decoder.cpp
    src/audit_log.cpp
    src/session_registry.cpp
    src/credential_provider.cpp
)
target_include_directories(guardian_core PUBLIC include)
target_link_libraries(guardian_core
    PUBLIC nlohmann_json::nlohmann_json
    PRIVATE httplib::httplib
)
if(WIN32)
  target_compile_definitions(guardian_core PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()

add_executable(ssh-guardian
    src/main.cpp
    src/admin_server.cpp
    src/ssh_proxy.cpp
)
target_link_libraries(ssh-guardian
    PRIVATE guardian_core
            ssh
            httplib::httplib
)
if(WIN32)
  target_link_libraries(ssh-guardian PRIVATE ws2_32)
endif()

include(CTest)
if(BUILD_TESTING)
  add_executable(guardian-tests tests/core_tests.cpp)
  target_link_libraries(guardian-tests PRIVATE guardian_core)
  add_test(NAME guardian-tests COMMAND guardian-tests)
endif()

install(TARGETS ssh-guardian RUNTIME DESTINATION bin)
install(DIRECTORY config/ DESTINATION etc/ssh-guardian)
