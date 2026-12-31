cmake_minimum_required(VERSION 3.20)
project(prg32-basic C ASM)

if (NOT DEFINED ENV{PRG32_HOME})
  message(SEND_ERROR "PRG32_HOME not set")
endif ()

set(PRG32_HOME "$ENV{PRG32_HOME}")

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
        src/math_p4.c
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
        src/easy_memory.h)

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

if(EMSCRIPTEN)
  message("Building for web")
  add_executable(prg32-basic
        ${SOURCE_FILES}
        src/libprg32_web.c
  )

  target_compile_definitions(prg32-basic PRIVATE PRG32_WASM _DEFAULT_SOURCE)

  target_include_directories(prg32-basic PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${PRG32_HOME}/components/prg32/include"
    "${PRG32_HOME}/components/prg32_audio/include"
  )

  target_compile_options(prg32-basic PRIVATE
      -std=c11 -O2 -Wall -Wextra -Werror
  )

  target_link_options(prg32-basic PRIVATE
      -sENVIRONMENT=web
      -sINITIAL_MEMORY=16MB
      -sNO_EXIT_RUNTIME=1
      -sEXPORTED_FUNCTIONS=_basic_init,_basic_update,_basic_draw,_web_get_fb,_web_push_key,_web_set_buttons,_web_calibrate,_web_end_frame,_web_set_sim_enabled
      -sEXPORTED_RUNTIME_METHODS=ccall,cwrap,HEAPU8,HEAPU16,UTF8ToString,stringToUTF8,lengthBytesUTF8
  )

  add_custom_command(
      OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/index.html"
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
              "${CMAKE_CURRENT_SOURCE_DIR}/web/index.html"
              "${CMAKE_CURRENT_BINARY_DIR}/index.html"
      DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/web/index.html"
      COMMENT "Copying web/index.html -> ${CMAKE_CURRENT_BINARY_DIR}/index.html"
  )
  add_custom_target(copy_web_index ALL DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/index.html")

elseif("${CMAKE_SYSTEM_PROCESSOR}" MATCHES "i686")
  # Native Linux Host Simulator (SDL3)
  message("Building for host")
  find_package(SDL3 REQUIRED)

  add_executable(prg32-basic
        ${SOURCE_FILES}
        src/main.c
        src/rpa_queue.c
        src/kgflags.h
        src/libprg32.c
    )

  target_compile_definitions(prg32-basic PRIVATE PRG32_HOST_SIM=1 _DEFAULT_SOURCE)

  target_include_directories(prg32-basic PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
        "${PRG32_HOME}/components/prg32/include"
        "${PRG32_HOME}/components/prg32_audio/include"
    )

  target_compile_options(prg32-basic PRIVATE
        -std=c11 -O2 -g -Wall -Wextra -Werror
    )

  target_link_libraries(prg32-basic ${SDL3_LIBRARIES} m)

  # ==============================================================================
  # TARGET 2: ESP32-P4 .prg32 Cartridge
  # ==============================================================================
else()
  set(MARCH "rv32imafc_zicsr_zifencei")
  set(MABI  "ilp32f")

  set(STUBS_S "${CMAKE_CURRENT_BINARY_DIR}/portable_stubs.S")
  set(CART_LD "${CMAKE_CURRENT_BINARY_DIR}/prg32_cart.ld")

  add_custom_command(
        OUTPUT "${STUBS_S}"
        COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/hacks/gen_stubs.py"
                --prg32-root "${PRG32_HOME}"
                --init basic_init --update basic_update --draw basic_draw
                --out "${STUBS_S}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/hacks/gen_stubs.py"
        COMMENT "Generating PRG32 ABI assembly stubs"
    )

  add_executable(cartridge.elf
    ${SOURCE_FILES}
    "${STUBS_S}"
    src/stdlib.c
    )

  add_custom_command(
      OUTPUT "${CART_LD}"
      COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/hacks/gen_ld.py"
              --prg32-root "${PRG32_HOME}"
              --entry prg32_entry_init
              --out "${CART_LD}"
      DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/hacks/gen_ld.py"
      COMMENT "Generating PRG32 linker script"
  )

  set_property(TARGET cartridge.elf APPEND PROPERTY LINK_DEPENDS "${CART_LD}")

  add_custom_target(generate_cart_ld DEPENDS "${CART_LD}")
  add_dependencies(cartridge.elf generate_cart_ld)
  target_compile_definitions(cartridge.elf PRIVATE PRG32_TARGET_P4=1 _DEFAULT_SOURCE)

  target_include_directories(cartridge.elf PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
        "${PRG32_HOME}/components/prg32/include"
        "${PRG32_HOME}/components/prg32_audio/include"
        "${PRG32_HOME}/main"
    )

  target_compile_options(cartridge.elf PRIVATE
        $<$<COMPILE_LANGUAGE:C>:-std=c99 -ffreestanding -fno-builtin -Os -fno-jump-tables -fno-tree-switch-conversion>
        -march=${MARCH}
        -mabi=${MABI}
        -mcmodel=medany
        -msmall-data-limit=0
        -Wall -Wextra -Werror
    )

  target_link_options(cartridge.elf PRIVATE
        -nostdlib
        -march=${MARCH}
        -mabi=${MABI}
        -mcmodel=medany
        -msmall-data-limit=0
        -Wl,--no-relax
        -Wl,-T,${CART_LD}
        -Wl,-Map,${CMAKE_CURRENT_BINARY_DIR}/cartridge.map
    )

  target_link_libraries(cartridge.elf PRIVATE m gcc)

  set(RAW_BIN     "${CMAKE_CURRENT_BINARY_DIR}/cartridge.bin")
  set(FINAL_PRG32 "${CMAKE_CURRENT_BINARY_DIR}/basic.prg32")

  add_custom_command(
        OUTPUT "${RAW_BIN}" "${FINAL_PRG32}"
        COMMAND "${CMAKE_OBJCOPY}" -O binary $<TARGET_FILE:cartridge.elf> "${RAW_BIN}"
        COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/hacks/pack_cart.py"
                --prg32-root "${PRG32_HOME}"
                --nm "${CMAKE_NM}"
                --elf $<TARGET_FILE:cartridge.elf>
                --bin "${RAW_BIN}"
                --name "PRG32-BASIC"
                --out "${FINAL_PRG32}"
        DEPENDS cartridge.elf "${CMAKE_CURRENT_SOURCE_DIR}/hacks/pack_cart.py"
        COMMENT "Packing CART_HEADER_V2 -> ${FINAL_PRG32}"
    )

  add_custom_target(pack_cartridge ALL DEPENDS "${FINAL_PRG32}")
endif()
