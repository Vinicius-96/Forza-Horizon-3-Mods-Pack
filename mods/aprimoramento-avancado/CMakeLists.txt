cmake_minimum_required(VERSION 3.20)
project(fh3_enhanced_tuning VERSION 0.12.2 LANGUAGES CXX RC)
include(cmake/versao_mod.cmake)

# Enhanced Tuning para FH3: compila com llvm-mingw (x86_64-w64-mingw32-clang++), igual ao FH3 Mod Platform.
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# A versão do platform com que este mod foi feito (include/fh3mod.h copiado da release 1.4.2, API 17).
set(FH3_PLATFORM_VERSION "1.4.2")

add_library(enhanced_tuning SHARED src/enhanced_tuning.cpp)
target_include_directories(enhanced_tuning PRIVATE include src)
target_compile_definitions(enhanced_tuning PRIVATE
    ET_VERSION="${PROJECT_VERSION}"
    FH3MOD_PLATFORM_VERSION="${FH3_PLATFORM_VERSION}"
    UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
# Memória do jogo: lida e escrita por ReadProcessMemory/WriteProcessMemory (__try/__except não pega nada neste compilador).
target_compile_options(enhanced_tuning PRIVATE -Wall -Wextra -fms-extensions -fno-exceptions "$<$<CONFIG:Release>:-O2>")
target_link_options(enhanced_tuning PRIVATE -static "$<$<CONFIG:Release>:-s>")
set_target_properties(enhanced_tuning PROPERTIES OUTPUT_NAME EnhancedTuning PREFIX "")
mod_identificar(enhanced_tuning NOME "Aprimoramento Avancado" ARQUIVO "EnhancedTuning.dll"
    DESCRICAO "Aprimoramento Avancado para Forza Horizon 3 (FH3 Mod Platform, somente offline)" AUTOR "Vinicius-96, base: Pantsedit/FH2-EnhancedTuning" LICENCA "GNU GPL v3")

# Teste da matemática (et_calc.h), roda no próprio Windows.
add_executable(test_calc tests/test_calc.cpp)
target_include_directories(test_calc PRIVATE src)
target_link_options(test_calc PRIVATE -static)
