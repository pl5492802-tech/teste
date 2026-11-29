cmake_minimum_required(VERSION 3.25)
project(default C)
# todo o codigo e os arquivos do jogo ficam na pasta source/
set(SRC ${CMAKE_CURRENT_SOURCE_DIR}/source)
# o atlas (as artes) vira um vetor C durante a compilacao
add_custom_command(OUTPUT atlas_data.c
    COMMAND python3 ${SRC}/gerar_atlas.py ${SRC}/atlas.bin atlas_data.c
    DEPENDS ${SRC}/gerar_atlas.py ${SRC}/atlas.bin VERBATIM)
# as gravacoes tambem viram vetores C
foreach(nome tiro lupa cigarro)
    add_custom_command(OUTPUT ${nome}_data.c
        COMMAND python3 ${SRC}/gerar_som.py ${SRC}/${nome}.bin ${nome}_data.c ${nome}
        DEPENDS ${SRC}/gerar_som.py ${SRC}/${nome}.bin VERBATIM)
    list(APPEND GRAVACOES ${CMAKE_CURRENT_BINARY_DIR}/${nome}_data.c)
endforeach()
# modo online (internet e System Link). Se o build quebrar por causa dele, troque ON por OFF.
option(JOGO_ONLINE "Modo online (internet e rede local)" ON)
if(JOGO_ONLINE)
    set(ONLINE_FONTES ${SRC}/rede.c)
endif()
add_executable(default ${SRC}/main.c ${SRC}/game.c ${SRC}/save.c ${SRC}/loja.c ${SRC}/ui.c ${SRC}/gfx.c ${SRC}/sintese.c ${SRC}/sons.c ${SRC}/som.c ${ONLINE_FONTES} ${CMAKE_CURRENT_BINARY_DIR}/atlas_data.c ${GRAVACOES})
if(JOGO_ONLINE)
    target_compile_definitions(default PRIVATE JOGO_ONLINE=1)
endif()
set_target_properties(default PROPERTIES C_STANDARD 17 C_EXTENSIONS ON)
target_include_directories(default PRIVATE ${SRC})
xsdk_add_xex(default)
