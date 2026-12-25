cmake_minimum_required(VERSION 3.16)
project(TankBattle LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC OFF)

# 默认生成 x64 可执行文件
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

add_executable(TankBattle WIN32
  src/main.cpp
  src/Game.cpp
  src/GameMap.cpp
  src/TankEntry.cpp
  src/Bullet.cpp
  src/Wall.cpp
  src/Bot.cpp
  src/PathFinder.cpp
  src/ResourceManager.cpp
  src/UI.cpp
  app.rc
)

target_compile_definitions(TankBattle PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
target_compile_options(TankBattle PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8 /W3 /MP>)
if(MSVC)
  # 使用多线程静态运行库，生成的 exe 不依赖 VC 运行库 DLL，便于拷走直接答辩运行
  set_property(TARGET TankBattle PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  target_link_options(TankBattle PRIVATE /SUBSYSTEM:WINDOWS)
endif()
target_link_libraries(TankBattle PRIVATE gdiplus winmm ole32)

# 自测/截图工具（控制台程序）
add_executable(TankBattleSelfTest
  tools/selftest.cpp
  app.rc
  src/Game.cpp
  src/GameMap.cpp
  src/TankEntry.cpp
  src/Bullet.cpp
  src/Wall.cpp
  src/Bot.cpp
  src/PathFinder.cpp
  src/ResourceManager.cpp
  src/UI.cpp
)
target_compile_definitions(TankBattleSelfTest PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN TB_BOT_DEBUG)
target_compile_options(TankBattleSelfTest PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8 /W3 /MP>)
if(MSVC)
  set_property(TARGET TankBattleSelfTest PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()
target_link_libraries(TankBattleSelfTest PRIVATE gdiplus winmm ole32 user32 gdi32)

# 将 res 资源目录复制到输出目录
add_custom_command(TARGET TankBattle POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory
    "${CMAKE_SOURCE_DIR}/res" "$<TARGET_FILE_DIR:TankBattle>/res"
)
add_custom_command(TARGET TankBattleSelfTest POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory
    "${CMAKE_SOURCE_DIR}/res" "$<TARGET_FILE_DIR:TankBattleSelfTest>/res"
)

# 压力测试工具（连续推进帧循环，无截图）
add_executable(TankBattleStress
  tools/stress.cpp
  app.rc
  src/Game.cpp
  src/GameMap.cpp
  src/TankEntry.cpp
  src/Bullet.cpp
  src/Wall.cpp
  src/Bot.cpp
  src/PathFinder.cpp
  src/ResourceManager.cpp
  src/UI.cpp
)
target_compile_definitions(TankBattleStress PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
target_compile_options(TankBattleStress PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8 /W3 /MP>)
if(MSVC)
  set_property(TARGET TankBattleStress PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()
target_link_libraries(TankBattleStress PRIVATE gdiplus winmm ole32 user32 gdi32)
add_custom_command(TARGET TankBattleStress POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory
    "${CMAKE_SOURCE_DIR}/res" "$<TARGET_FILE_DIR:TankBattleStress>/res"
)

# 实验数据采集工具（地图/寻路/性能统计）
add_executable(TankBattleAnalytics
  tools/analytics.cpp
  app.rc
  src/Game.cpp
  src/GameMap.cpp
  src/TankEntry.cpp
  src/Bullet.cpp
  src/Wall.cpp
  src/Bot.cpp
  src/PathFinder.cpp
  src/ResourceManager.cpp
  src/UI.cpp
)
target_compile_definitions(TankBattleAnalytics PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
target_compile_options(TankBattleAnalytics PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8 /W3 /MP>)
if(MSVC)
  set_property(TARGET TankBattleAnalytics PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()
target_link_libraries(TankBattleAnalytics PRIVATE gdiplus winmm ole32 user32 gdi32)
add_custom_command(TARGET TankBattleAnalytics POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory
    "${CMAKE_SOURCE_DIR}/res" "$<TARGET_FILE_DIR:TankBattleAnalytics>/res"
)
