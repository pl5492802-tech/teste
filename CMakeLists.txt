cmake_minimum_required(VERSION 3.25)
project(default C)
# o atlas (as artes) vira um vetor C durante a compilacao
add_custom_command(OUTPUT atlas_data.c
    COMMAND python3 ${CMAKE_CURRENT_SOURCE_DIR}/gerar_atlas.py ${CMAKE_CURRENT_SOURCE_DIR}/atlas.bin atlas_data.c
    DEPENDS gerar_atlas.py atlas.bin VERBATIM)
add_executable(default main.c game.c ui.c gfx.c online.c ${CMAKE_CURRENT_BINARY_DIR}/atlas_data.c)
set_target_properties(default PROPERTIES C_STANDARD 17 C_EXTENSIONS ON)
target_include_directories(default PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
xsdk_add_xex(default)
