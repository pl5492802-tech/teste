cmake_minimum_required(VERSION 3.25)
project(default C)
# o atlas (as artes) vira um vetor C durante a compilacao
add_custom_command(OUTPUT atlas_data.c
    COMMAND python3 ${CMAKE_CURRENT_SOURCE_DIR}/gerar_atlas.py ${CMAKE_CURRENT_SOURCE_DIR}/atlas.bin atlas_data.c
    DEPENDS gerar_atlas.py atlas.bin VERBATIM)
# as gravacoes tambem viram vetores C
foreach(nome tiro lupa cigarro)
    add_custom_command(OUTPUT ${nome}_data.c
        COMMAND python3 ${CMAKE_CURRENT_SOURCE_DIR}/gerar_som.py ${CMAKE_CURRENT_SOURCE_DIR}/${nome}.bin ${nome}_data.c ${nome}
        DEPENDS gerar_som.py ${nome}.bin VERBATIM)
    list(APPEND GRAVACOES ${CMAKE_CURRENT_BINARY_DIR}/${nome}_data.c)
endforeach()
add_executable(default main.c game.c save.c ui.c gfx.c sintese.c sons.c som.c ${CMAKE_CURRENT_BINARY_DIR}/atlas_data.c ${GRAVACOES})
set_target_properties(default PROPERTIES C_STANDARD 17 C_EXTENSIONS ON)
target_include_directories(default PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
xsdk_add_xex(default)
