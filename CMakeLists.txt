cmake_minimum_required(VERSION 3.15)

set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR i686)

set(CMAKE_C_FLAGS_INIT "-m32")
set(CMAKE_CXX_FLAGS_INIT "-m32")
set(CMAKE_EXE_LINKER_FLAGS_INIT "-m32")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "-m32")

project(prg32_basic C)

set_property(GLOBAL PROPERTY FIND_LIBRARY_USE_LIB32_PATHS TRUE)
set_property(GLOBAL PROPERTY FIND_LIBRARY_USE_LIB64_PATHS FALSE)

find_package(SDL3 REQUIRED)

if (NOT DEFINED ENV{PRG32_HOME})
  message(SEND_ERROR "PRG32_HOME not set")
endif ()

set(PRG32_HOME "$ENV{PRG32_HOME}")

set(QNUM_REPO "https://github.com/Aviato-Dynamics/Qnum.git")
set(EASY_MEM_REPO "https://github.com/EasyMem/easy_memory.git")
set(RPA_QUEUE_REPO "https://github.com/chrismerck/rpa_queue.git")
set(KGFLAGS_REPO "https://github.com/kgabis/kgflags.git")

set(SOURCE_FILES
        src/arena.c
        src/basic_rt.c
        src/lexer.c
        src/parser.c
        src/symbol_table.c
        src/expression.c
        src/console.c
        src/builtin.c
        src/fp.c
        src/input_handler.c
        src/list.c
        src/shell.c
        src/gfx.c
        src/shell_command.c
        src/dir_command.c
        src/editor.c
        src/interpreter.c
        src/constants.c
        src/strconv.c
        src/qnum.h
        src/easy_memory.h)

add_custom_command(
  OUTPUT ${PROJECT_SOURCE_DIR}/src/qnum.h
  COMMAND rm -rf "${PROJECT_BINARY_DIR}/Qnum"
  COMMAND git clone ${QNUM_REPO} "${PROJECT_BINARY_DIR}/Qnum"
  COMMAND cp "${PROJECT_BINARY_DIR}/Qnum/qnum.h" "${PROJECT_SOURCE_DIR}/src"
)

add_custom_command(
  OUTPUT ${PROJECT_SOURCE_DIR}/src/easy_memory.h
  COMMAND rm -rf "${PROJECT_BINARY_DIR}/easy_memory"
  COMMAND git clone ${EASY_MEM_REPO} "${PROJECT_BINARY_DIR}/easy_memory"
  COMMAND cp "${PROJECT_BINARY_DIR}/easy_memory/easy_memory.h" "${PROJECT_SOURCE_DIR}/src"
)

add_custom_command(
  OUTPUT ${PROJECT_SOURCE_DIR}/src/rpa_queue.c
  COMMAND rm -rf "${PROJECT_BINARY_DIR}/rpa_queue"
  COMMAND git clone ${RPA_QUEUE_REPO} "${PROJECT_BINARY_DIR}/rpa_queue"
  COMMAND cp "${PROJECT_BINARY_DIR}/rpa_queue/rpa_queue.h" "${PROJECT_SOURCE_DIR}/src"
  COMMAND cp "${PROJECT_BINARY_DIR}/rpa_queue/rpa_queue.c" "${PROJECT_SOURCE_DIR}/src"
)

add_custom_command(
  OUTPUT ${PROJECT_SOURCE_DIR}/src/kgflags.h
  COMMAND rm -rf "${PROJECT_BINARY_DIR}/kgflags"
  COMMAND git clone ${KGFLAGS_REPO} "${PROJECT_BINARY_DIR}/kgflags"
  COMMAND cp "${PROJECT_BINARY_DIR}/kgflags/kgflags.h" "${PROJECT_SOURCE_DIR}/src"
)

if (NOT DEFINED ENV{ESP_PYTHON})
  message(WARNING "ESP SDK not initialized, I won't be able to build cartridge")
else()
  set(PYTHON_EXE "$ENV{IDF_PYTHON_ENV_PATH}/bin/$ENV{ESP_PYTHON}")

  add_custom_command(
    OUTPUT ${PROJECT_BINARY_DIR}/basic.prg32
    DEPENDS hacks/build-cartridge.py ${PROJECT_SOURCE_DIR}/src/qnum.h ${PROJECT_SOURCE_DIR}/src/easy_memory.h
    COMMAND ${PYTHON_EXE} -u ${PROJECT_SOURCE_DIR}/hacks/build-cartridge.py ${PROJECT_SOURCE_DIR} ${PROJECT_BINARY_DIR}
  )

  add_custom_target(cartridge
    DEPENDS ${PROJECT_BINARY_DIR}/basic.prg32
  )

  add_custom_target(upload-cartridge
    DEPENDS ${PROJECT_BINARY_DIR}/basic.prg32
    COMMAND ${PYTHON_EXE} -u ${PROJECT_SOURCE_DIR}/hacks/upload-cartridge.py ${PROJECT_BINARY_DIR}
  )
endif ()

add_executable(prg32-basic
  ${SOURCE_FILES}
  src/main.c
  src/rpa_queue.c
  src/kgflags.h
  src/libprg32.c
)

target_link_libraries(prg32-basic ${SDL3_LIBRARIES})

set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -g")

target_include_directories(prg32-basic PRIVATE
  src
  ${PRG32_HOME}/components/prg32/include
  ${PRG32_HOME}/components/prg32_audio/include)
