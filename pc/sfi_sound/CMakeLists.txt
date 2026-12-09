# SFiサウンド(PC アプリ)
#
# いまは通信の試作の分(sfi_core の通信部分、sfi_probe、試験)だけ。
# 画面(Dear ImGui など)は詳細設計書 その 2 の段階 1 で足す。
cmake_minimum_required(VERSION 3.20)
project(sfi_sound LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(MSVC)
  add_compile_options(/utf-8 /W4)          # ソースの日本語を正しく読む
  add_compile_definitions(_CRT_SECURE_NO_WARNINGS NOMINMAX)
else()
  add_compile_options(-Wall -Wextra)
endif()

# エフェクタと共有するファイル
set(EFFECTOR_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../../app/effector)

find_package(Threads REQUIRED)

add_library(sfi_core STATIC
  ${EFFECTOR_DIR}/link/sfi_protocol.cpp
  src/serial_port.cpp
  src/receiver.cpp
)
target_include_directories(sfi_core PUBLIC src ${EFFECTOR_DIR})
target_link_libraries(sfi_core PUBLIC Threads::Threads)

add_executable(sfi_probe tools/sfi_probe.cpp)
target_link_libraries(sfi_probe PRIVATE sfi_core)

# ---- 試験(ctest で動かす)----
enable_testing()

add_executable(receiver_test test/receiver_test.cpp)
target_link_libraries(receiver_test PRIVATE sfi_core)
add_test(NAME receiver COMMAND receiver_test)

# エフェクタ側(Pi)の通信部品も PC で試す
add_executable(sfi_protocol_test ${EFFECTOR_DIR}/link/test/sfi_protocol_test.cpp)
target_include_directories(sfi_protocol_test PRIVATE ${EFFECTOR_DIR}/link)
target_link_libraries(sfi_protocol_test PRIVATE sfi_core)
add_test(NAME sfi_protocol COMMAND sfi_protocol_test)

add_executable(link_test ${EFFECTOR_DIR}/link/test/link_test.cpp ${EFFECTOR_DIR}/link/link.cpp)
target_include_directories(link_test PRIVATE ${EFFECTOR_DIR}/link)
target_link_libraries(link_test PRIVATE sfi_core)
add_test(NAME link COMMAND link_test)

# 開発用:Pi の代わりに擬似端末へ送る(Linux・macOS のみ)
if(NOT WIN32)
  add_executable(sfi_fakepi tools/sfi_fakepi.cpp ${EFFECTOR_DIR}/link/link.cpp)
  target_link_libraries(sfi_fakepi PRIVATE sfi_core)
endif()
