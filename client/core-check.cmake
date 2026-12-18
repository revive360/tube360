# O núcleo que fala com o YouTube (client/src/yt) é um repositório privado, montado como submódulo; o build oficial vem do CI.
# Todo CMake de topo que usa o núcleo inclui este arquivo antes de qualquer outra coisa.
if(NOT EXISTS "${CMAKE_CURRENT_LIST_DIR}/src/yt/CMakeLists.txt")
  message(FATAL_ERROR
    "client/src/yt is missing: the Tube360 core (everything that talks to YouTube) lives in a private repository "
    "(revive360/tube360-core) mounted as a git submodule, so this checkout cannot be built on its own.\n"
    "Official builds come from the project's CI; the open-source parts of the repo build only together with the core.\n"
    "With access: git submodule update --init client/src/yt")
endif()
