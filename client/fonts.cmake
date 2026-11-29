# Fontes da interface embutidas no executável como reserva: o TTF ao lado do xex continua valendo primeiro (src/font_source.hpp).
file(GLOB TUBE360_FONT_FILES CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/assets/inter-*.ttf ${CMAKE_CURRENT_LIST_DIR}/assets/noto-sans-arabic-*.ttf)
set(TUBE360_FONT_SOURCE ${CMAKE_CURRENT_BINARY_DIR}/embedded_fonts.c)
add_custom_command(OUTPUT ${TUBE360_FONT_SOURCE}
  COMMAND python3 ${CMAKE_CURRENT_LIST_DIR}/../tools/embed-fonts.py ${TUBE360_FONT_SOURCE} ${TUBE360_FONT_FILES}
  DEPENDS ${TUBE360_FONT_FILES} ${CMAKE_CURRENT_LIST_DIR}/../tools/embed-fonts.py)
