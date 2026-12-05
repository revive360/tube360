# Fontes da interface embutidas no executável como reserva: o TTF ao lado do xex continua valendo primeiro (src/font_source.hpp).
# Só as 4 Inter (+270 KB): são as que o app exige para abrir. As Noto Arabic custariam +1,1 MB no xex e o app abre sem elas (decisão do dono).
file(GLOB TUBE360_FONT_FILES CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/assets/inter-*.ttf)
set(TUBE360_FONT_SOURCE ${CMAKE_CURRENT_BINARY_DIR}/embedded_fonts.c)
add_custom_command(OUTPUT ${TUBE360_FONT_SOURCE}
  COMMAND python3 ${CMAKE_CURRENT_LIST_DIR}/../tools/embed-fonts.py ${TUBE360_FONT_SOURCE} ${TUBE360_FONT_FILES}
  DEPENDS ${TUBE360_FONT_FILES} ${CMAKE_CURRENT_LIST_DIR}/../tools/embed-fonts.py)
