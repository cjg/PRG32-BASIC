
source_dir := justfile_directory()
build_dir := join(source_dir, "build")
python_exe := join(env("IDF_PYTHON_ENV_PATH", ""), "bin", env("ESP_PYTHON", ""))

export TOOLCHAIN_host := join(justfile_directory(), "cmake", "i686-toolchain.cmake")
export TOOLCHAIN_device := join(justfile_directory(), "cmake", "riscv32-p4-toolchain.cmake")
export TOOLCHAIN_web := join(env("EMSDK", ""), "upstream", "emscripten", "cmake", "Modules", "Platform", "Emscripten.cmake")

build build_type="host":
    if [ "{{ build_type }}" != "host" ] && [ "{{ build_type }}" != "device" ] && [ "{{ build_type }}" != "web" ]; then echo "Build type should be host, device, or web"; exit -1; fi
    if [ "{{ build_type }}" = "web" ] && [ ! -f "${TOOLCHAIN_web}" ]; then echo "EMSDK not set or Emscripten toolchain not found: ${TOOLCHAIN_web}"; exit -1; fi
    mkdir -p "{{ build_dir }}-{{ build_type }}"
    (cd "{{ build_dir }}-{{ build_type }}" && cmake -DCMAKE_TOOLCHAIN_FILE=${TOOLCHAIN_{{ build_type }}} -DCMAKE_EXPORT_COMPILE_COMMANDS=1 ..)
    make -C "{{ build_dir }}-{{ build_type }}"

run type="web": (build type)
    #!/usr/bin/env bash
    set -eu
    python3 -m http.server 8000 -d build-web
    
build-cartridge: ensure-prg32-env
    mkdir -p {{ build_dir }}
    {{ python_exe }} -u {{ source_dir }}/hacks/build-cartridge.py {{ source_dir }} {{ build_dir }}

upload-cartridge: (build "device")
    {{ python_exe }} -u {{ source_dir }}/hacks/upload-cartridge.py "{{ build_dir }}-device"

ensure-prg32-env:
    @echo "IDF_HOME: {{ env("IDF_PYTHON_ENV_PATH") }}"
    @echo "PRG32_HOME: {{ env("PRG32_HOME") }}"
