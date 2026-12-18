# Capa do Aurora: gravação só em placeholder ou arquivo ausente, raízes, launch.ini e a arte embutida, numa árvore falsa de Aurora (sem rede nem GPU).
set(AURORA_ART_TEST_SOURCE ${CMAKE_CURRENT_BINARY_DIR}/aurora-art-test-embedded.c)
add_custom_command(OUTPUT ${AURORA_ART_TEST_SOURCE}
  COMMAND python3 ${CMAKE_CURRENT_LIST_DIR}/../../tools/embed-aurora-art.py ${AURORA_ART_TEST_SOURCE} ${TUBE360_AURORA_FILES}
  DEPENDS ${TUBE360_AURORA_FILES} ${CMAKE_CURRENT_LIST_DIR}/../../tools/embed-aurora-art.py)
add_executable(aurora-art-test EXCLUDE_FROM_ALL "${CMAKE_CURRENT_LIST_DIR}/test.cpp" ${AURORA_ART_TEST_SOURCE})
target_include_directories(aurora-art-test PRIVATE "${CMAKE_CURRENT_LIST_DIR}/../../client/src" "${CMAKE_CURRENT_LIST_DIR}/../../client/third_party")
target_compile_definitions(aurora-art-test PRIVATE AURORA_ART_DIR="${CMAKE_CURRENT_LIST_DIR}/../../art/aurora")
target_compile_options(aurora-art-test PRIVATE -O1 -g -Wall -Wno-missing-field-initializers)
target_link_libraries(aurora-art-test PRIVATE SDL3::SDL3)
