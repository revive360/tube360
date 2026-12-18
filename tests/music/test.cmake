# Frente M (0.4.5): velocidade, sem pausa entre faixas, crossfade, qualidade do áudio e podcasts da Música.
add_executable(music-player-test EXCLUDE_FROM_ALL ../tests/music/player_test.cpp ../tests/music/fixture_transport.cpp)
target_include_directories(music-player-test PRIVATE src third_party)
target_link_libraries(music-player-test PRIVATE tube360-cast tube360-yt tube360-ffmpeg SDL3::SDL3)
# Core da Música: a escada de áudio do /player (139, 140, 141) e a aba Podcasts do YouTube Music, com transporte falso.
add_executable(music-core-test EXCLUDE_FROM_ALL ../tests/music/core_test.cpp)
target_include_directories(music-core-test PRIVATE src third_party)
target_compile_definitions(music-core-test PRIVATE PICOJSON_USE_LOCALE=0 MUSIC_FIXTURES="${CMAKE_CURRENT_LIST_DIR}/../../client/src/yt/bench/catalog/fixtures")
target_link_libraries(music-core-test PRIVATE tube360-yt)
# O teste de catálogo do core (episódios de podcast com duração falada etc.), ligado ao tube360-yt desta árvore.
add_executable(music-catalog-test EXCLUDE_FROM_ALL ../client/src/yt/bench/catalog/test.cpp)
target_include_directories(music-catalog-test PRIVATE src third_party)
target_compile_definitions(music-catalog-test PRIVATE PICOJSON_USE_LOCALE=0)
target_link_libraries(music-catalog-test PRIVATE tube360-yt)
