# Identificação da DLL e compilação reproduzível. Cada mod tem a sua cópia em cmake/ (assim compila sozinho, sem esta pasta).
# Uso: mod_identificar(alvo NOME "Dev Menu" ARQUIVO "DesbloqueioMenus.dll" DESCRICAO "..." AUTOR "..." LICENCA "...")
function(mod_identificar alvo)
    cmake_parse_arguments(M "" "NOME;ARQUIVO;DESCRICAO;AUTOR;LICENCA" "" ${ARGN})
    set(MOD_RC "${CMAKE_CURRENT_BINARY_DIR}/versao_${alvo}.h")
    file(WRITE "${MOD_RC}.novo" "#define MOD_V1 ${PROJECT_VERSION_MAJOR}\n#define MOD_V2 ${PROJECT_VERSION_MINOR}\n#define MOD_V3 ${PROJECT_VERSION_PATCH}\n#define MOD_VERSAO \"${PROJECT_VERSION}\"\n#define MOD_NOME \"${M_NOME}\"\n#define MOD_ARQUIVO \"${M_ARQUIVO}\"\n#define MOD_DESCRICAO \"${M_DESCRICAO}\"\n#define MOD_AUTOR \"${M_AUTOR}\"\n#define MOD_LICENCA \"${M_LICENCA}\"\n")
    file(COPY_FILE "${MOD_RC}.novo" "${MOD_RC}" ONLY_IF_DIFFERENT)
    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/versao_${alvo}.rc" "#include \"versao_${alvo}.h\"\n#include \"versao_mod.rc\"\n")
    target_sources(${alvo} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/versao_${alvo}.rc")
    set_source_files_properties("${CMAKE_CURRENT_BINARY_DIR}/versao_${alvo}.rc" PROPERTIES
        INCLUDE_DIRECTORIES "${CMAKE_CURRENT_BINARY_DIR};${CMAKE_CURRENT_FUNCTION_LIST_DIR}" LANGUAGE RC)
    # sem data/hora no arquivo: o mesmo código gera sempre a mesma DLL (mesmo SHA-256)
    target_link_options(${alvo} PRIVATE -Wl,--no-insert-timestamp)
endfunction()
