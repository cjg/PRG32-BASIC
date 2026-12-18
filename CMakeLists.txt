cmake_minimum_required(VERSION 3.15)
project(prg32_basic C)

set(CACHE{BUILD_TYPE} TYPE STRING HELP "Set the build type, either 'cartridge' or 'host'" VALUE "host")

if (NOT DEFINED BUILD_TYPE)
    message(SEND_ERROR "'BUILD_TYPE' not defined")
endif ()

if (NOT DEFINED ENV{PRG32_HOME})
    message(SEND_ERROR "PRG32_HOME not set")
endif ()

set(PRG32_HOME "$ENV{PRG32_HOME}")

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
        src/shell.c
        src/shell_command.c
        src/dir_command.c
        src/editor.c
        src/interpreter.c
        src/constants.c
        src/qnum.h
        src/easy_memory.h)

add_custom_command(
        OUTPUT ${PROJECT_SOURCE_DIR}/src/qnum.h
        COMMAND rm -rf "${PROJECT_BINARY_DIR}/Qnum"
        COMMAND git clone https://github.com/Aviato-Dynamics/Qnum.git "${PROJECT_BINARY_DIR}/Qnum"
        COMMAND cp "${PROJECT_BINARY_DIR}/Qnum/qnum.h" "${PROJECT_SOURCE_DIR}/src"
)

add_custom_command(
        OUTPUT ${PROJECT_SOURCE_DIR}/src/easy_memory.h
        COMMAND rm -rf "${PROJECT_BINARY_DIR}/easy_memory"
        COMMAND git clone https://github.com/EasyMem/easy_memory.git "${PROJECT_BINARY_DIR}/easy_memory"
        COMMAND cp "${PROJECT_BINARY_DIR}/easy_memory/easy_memory.h" "${PROJECT_SOURCE_DIR}/src"
)

if ("${BUILD_TYPE}" STREQUAL "cartridge")
    enable_language(C ASM)

    set(CMAKE_SYSTEM_NAME Generic)

    set(CMAKE_C_COMPILER riscv32-esp-elf-gcc)
    set(CMAKE_ASM_COMPILER riscv32-esp-elf-gcc)

    set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -march=rv32imc_zicsr -mabi=ilp32 -ffreestanding -fno-builtin -Os")
    set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -mcmodel=medany -msmall-data-limit=0 -fno-jump-tables -fno-tree-switch-conversion")

    set(CMAKE_ASM_FLAGS "${CMAKE_ASM_FLAGS} -march=rv32imc_zicsr -mabi=ilp32 -x assembler-with-cpp")

    set(CMAKE_C_LINK_FLAGS "-Wl,--no-relax -Wl,-T,${PROJECT_BINARY_DIR}/cart.ld -nostdlib")

    set(CMAKE_C_STANDARD 99)
    set(CMAKE_C_STANDARD_REQUIRED ON)

    if (NOT DEFINED ENV{ESP_PYTHON})
        message(SEND_ERROR "ESP SDK not initialized")
    endif ()


    set(PYTHON_EXE "$ENV{IDF_PYTHON_ENV_PATH}/bin/$ENV{ESP_PYTHON}")

    add_custom_command(
            OUTPUT ${PROJECT_BINARY_DIR}/portable_stubs.S
            DEPENDS hacks/generate-stubs-and-linker.py
            COMMAND ${PYTHON_EXE} -u ${PROJECT_SOURCE_DIR}/hacks/generate-stubs-and-linker.py ${PRG32_HOME} ${PROJECT_BINARY_DIR}/portable_stubs.S ${PROJECT_BINARY_DIR}/cart.ld
    )

    add_executable(prg32-basic
            ${PROJECT_BINARY_DIR}/portable_stubs.S
            src/compiler_builtins.c
            ${SOURCE_FILES}
    )

    target_compile_definitions(prg32-basic
            PRIVATE
            NDEBUG
    )

    add_custom_command(
            OUTPUT ${PROJECT_BINARY_DIR}/basic.prg32
            DEPENDS hacks/build-cartridge.py prg32-basic
            COMMAND ${PYTHON_EXE} -u ${PROJECT_SOURCE_DIR}/hacks/build-cartridge.py ${PROJECT_SOURCE_DIR} ${PROJECT_BINARY_DIR}
    )

    add_custom_target(cartridge
            DEPENDS ${PROJECT_BINARY_DIR}/basic.prg32
    )

    add_custom_target(upload-cartridge
            DEPENDS ${PROJECT_BINARY_DIR}/basic.prg32
            COMMAND ${PYTHON_EXE} -u ${PROJECT_SOURCE_DIR}/hacks/upload-cartridge.py ${PROJECT_BINARY_DIR}
    )
elseif ("${BUILD_TYPE}" STREQUAL "host")
    message("Build host")
    add_executable(prg32-basic
            ${SOURCE_FILES}
            src/main.c
            src/prg32_api.c
    )

    set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -g")

    target_compile_definitions(prg32-basic
            PRIVATE
            PRG32_BASIC_DEBUG
    )
else ()
    message(SEND_ERROR "Invalid BUILD_TYPE '${BUILD_TYPE}' expected either 'cartridge' or 'host'")
endif ()

target_include_directories(prg32-basic PRIVATE src ${PRG32_HOME}/components/prg32/include ${PRG32_HOME}/components/prg32_audio/include)
