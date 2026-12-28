cmake_minimum_required(VERSION 3.21)
project(travel LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

if (CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  add_compile_options(-finput-charset=UTF-8 -fexec-charset=UTF-8 -Wall -Wextra)
endif()

find_package(Qt6 REQUIRED COMPONENTS Widgets Network)
find_package(Threads REQUIRED)
qt_standard_project_setup()

# 核心库：不依赖 Qt（可在无界面环境下单测 / 基准测试）
add_library(ds_core STATIC
  src/core/Sha256.cpp
  src/core/Huffman.cpp
  src/store/DataStore.cpp
  src/index/DiaryIndex.cpp
  src/index/SceneIndex.cpp
  src/service/AppService.cpp
  src/service/AiAssistant.cpp
)
target_include_directories(ds_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)

# 界面程序
qt_add_executable(travel WIN32
  src/app/main.cpp
  src/ui/Icons.cpp
  src/ui/Widgets.cpp
  src/ui/MapCanvas.cpp
  src/ui/LoginDialog.cpp
  src/ui/MainWindow.cpp
  src/ui/DiaryDialog.cpp
  src/ui/AigcDialog.cpp
  src/ui/AssistantDialog.cpp
  src/ui/WorldMapDialog.cpp
  include/ui/LoginDialog.h
  include/ui/MainWindow.h
  include/ui/MapCanvas.h
  include/ui/Widgets.h
  include/ui/DiaryDialog.h
  include/ui/AigcDialog.h
  include/ui/AssistantDialog.h
  include/ui/WorldMapDialog.h
)
target_link_libraries(travel PRIVATE ds_core Qt6::Widgets Qt6::Network)

# 核心层测试
add_executable(test_core tests/test_core.cpp)
target_link_libraries(test_core PRIVATE ds_core)

# E4–E7 对比实验（无 Qt；输出 docs/experiments/E*.csv）
add_executable(bench_core tests/bench/bench_core.cpp)
target_link_libraries(bench_core PRIVATE ds_core Threads::Threads)
if (WIN32)
  target_link_libraries(bench_core PRIVATE psapi)
endif()

enable_testing()
add_test(NAME core COMMAND test_core WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})

# 运行所需数据拷到可执行文件旁
add_custom_command(TARGET travel POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory
          ${CMAKE_CURRENT_SOURCE_DIR}/data $<TARGET_FILE_DIR:travel>/data)
add_custom_command(TARGET test_core POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory
          ${CMAKE_CURRENT_SOURCE_DIR}/data $<TARGET_FILE_DIR:test_core>/data)
