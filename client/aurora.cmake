# Capa, fundo e ícone do Tube360 no Aurora, embutidos no executável (src/aurora_art.hpp, docs/AURORA-ART.md):
# a atualização automática só troca o tube360.xex, então é por ele que a arte chega a quem já tem o app. Só Python no build.
file(GLOB TUBE360_AURORA_FILES CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/../art/aurora/*.asset)
set(TUBE360_AURORA_SOURCE ${CMAKE_CURRENT_BINARY_DIR}/embedded_aurora_art.c)
add_custom_command(OUTPUT ${TUBE360_AURORA_SOURCE}
  COMMAND python3 ${CMAKE_CURRENT_LIST_DIR}/../tools/embed-aurora-art.py ${TUBE360_AURORA_SOURCE} ${TUBE360_AURORA_FILES}
  DEPENDS ${TUBE360_AURORA_FILES} ${CMAKE_CURRENT_LIST_DIR}/../tools/embed-aurora-art.py)
