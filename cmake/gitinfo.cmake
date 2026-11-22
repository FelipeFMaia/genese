# =============================================================================
# gitinfo.cmake — Gera o cabeçalho gitinfo.h com a PROVENIÊNCIA do código (docs/AUDITORIA_FASE3, G4)
# Uso:  cmake -DSRC=<raiz do repositório> -DOUT=<gitinfo.h> -P cmake/gitinfo.cmake
# Rodado a CADA build (alvo genese_gitinfo), não só na configuração: o hash tem de refletir o
# código que foi compilado. Escreve o arquivo só se o conteúdo mudou (não recompila à toa).
#   GENESE_GIT_DESCRIBE  `git describe --always --dirty --abbrev=12` ("-dirty" = há mudança local
#                        em arquivo rastreado)
#   GENESE_GIT_DIFF_MD5  md5 de `git diff HEAD` (distingue duas árvores "dirty" diferentes)
#   GENESE_GIT_UNTRACKED nº de arquivos novos ainda fora do git (o diff não os cobre)
# =============================================================================
find_program(GIT_BIN git)
set(DESC "unknown")
set(DMD5 "unknown")
set(UNT "-1")
if(GIT_BIN)
  execute_process(COMMAND ${GIT_BIN} -C ${SRC} describe --always --dirty --abbrev=12
                  OUTPUT_VARIABLE DESC OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET RESULT_VARIABLE R1)
  if(NOT R1 EQUAL 0)
    set(DESC "unknown")
  endif()
  execute_process(COMMAND ${GIT_BIN} -C ${SRC} diff HEAD OUTPUT_VARIABLE DIFF ERROR_QUIET RESULT_VARIABLE R2)
  if(R2 EQUAL 0)
    string(MD5 DMD5 "${DIFF}")
  endif()
  execute_process(COMMAND ${GIT_BIN} -C ${SRC} ls-files --others --exclude-standard
                  OUTPUT_VARIABLE UNTR ERROR_QUIET RESULT_VARIABLE R3)
  if(R3 EQUAL 0)
    string(REGEX MATCHALL "\n" NL "${UNTR}")
    list(LENGTH NL UNT)
  endif()
endif()
set(CONTENT "#pragma once\n#define GENESE_GIT_DESCRIBE \"${DESC}\"\n#define GENESE_GIT_DIFF_MD5 \"${DMD5}\"\n#define GENESE_GIT_UNTRACKED ${UNT}\n")
set(OLD "")
if(EXISTS ${OUT})
  file(READ ${OUT} OLD)
endif()
if(NOT "${OLD}" STREQUAL "${CONTENT}")
  file(WRITE ${OUT} "${CONTENT}")
endif()
