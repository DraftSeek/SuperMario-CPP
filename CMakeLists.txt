cmake_minimum_required(VERSION 3.16)
project(MarioGame CXX)

set(CMAKE_CXX_STANDARD 17)

# 把项目根目录加入头文件搜索路径
include_directories(${CMAKE_CURRENT_SOURCE_DIR})

# SDL3 路径
set(SDL3_DIR "D:/SDL3/x86_64-w64-mingw32")
include_directories(${SDL3_DIR}/include)
link_directories(${SDL3_DIR}/lib)

# 编译游戏逻辑 DLL
add_library(MarioLogic SHARED MarioLogic.cpp)
target_compile_definitions(MarioLogic PRIVATE MARIO_LOGIC_EXPORTS)
set_target_properties(MarioLogic PROPERTIES PREFIX "")
target_include_directories(MarioLogic PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

# 主程序（加 winmm 播放 WAV）
add_executable(MarioGame main.cpp)
target_link_libraries(MarioGame PRIVATE mingw32 winmm SDL3 SDL3_image MarioLogic)
target_include_directories(MarioGame PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

# 编译后自动复制 DLL 到 build 目录
add_custom_command(TARGET MarioGame POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${SDL3_DIR}/bin/SDL3.dll"
        $<TARGET_FILE_DIR:MarioGame>
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${SDL3_DIR}/bin/SDL3_image.dll"
        $<TARGET_FILE_DIR:MarioGame>
    COMMENT "复制 SDL3 DLL 到输出目录"
)

# 编译后把 assets 素材目录整份复制到 build，保证 exe 旁边有图有声音
add_custom_command(TARGET MarioGame POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/assets"
        $<TARGET_FILE_DIR:MarioGame>/assets
    COMMENT "复制 assets 素材到输出目录"
)