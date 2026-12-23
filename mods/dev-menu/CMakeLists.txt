cmake_minimum_required(VERSION 3.20)
project(fh3_desbloqueio_menus VERSION 1.28.2 LANGUAGES CXX RC)
include(cmake/versao_mod.cmake)

# Desbloqueio de Menus para FH3: compila com llvm-mingw (x86_64-w64-mingw32-clang++), igual ao FH3 Mod Platform.
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()
set(FH3_PLATFORM_VERSION "1.4.2")

# 1.26.0: nada do jogo entra na compilação. Tudo o que o mod precisa do jogo (vagas de Byron Bay, perfis e HUD do
# minimapa, rota da Golias (Asfalto), grid da largada, tiles do mapa nítido e com relevo, imagens do minimapa inteiro) é
# montado ao rodar, a partir da cópia do jogo de quem instalou (src/gerador). Antes: tools/*.pl na compilação.

add_library(desbloqueio_menus SHARED src/desbloqueio_menus.cpp)
target_include_directories(desbloqueio_menus PRIVATE include src)
target_link_libraries(desbloqueio_menus PRIVATE bcrypt ole32)
target_compile_definitions(desbloqueio_menus PRIVATE
    DM_VERSION="${PROJECT_VERSION}"
    FH3MOD_PLATFORM_VERSION="${FH3_PLATFORM_VERSION}"
    UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_compile_options(desbloqueio_menus PRIVATE -Wall -Wextra -fms-extensions -fno-exceptions "$<$<CONFIG:Release>:-O2>")
target_link_options(desbloqueio_menus PRIVATE -static "$<$<CONFIG:Release>:-s>")
set_target_properties(desbloqueio_menus PROPERTIES OUTPUT_NAME DesbloqueioMenus PREFIX "")
mod_identificar(desbloqueio_menus NOME "Dev Menu" ARQUIVO "DesbloqueioMenus.dll"
    DESCRICAO "Dev Menu para Forza Horizon 3 (FH3 Mod Platform, somente offline)" AUTOR "Vinicius-96" LICENCA "GNU GPL v3")
