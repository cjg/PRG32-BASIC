
source_dir := justfile_directory()
build_dir := join(source_dir, "build")
python_exe := join(env("IDF_PYTHON_ENV_PATH", ""), "bin", env("ESP_PYTHON", ""))

build:
    mkdir -p {{build_dir}}
    (cd {{build_dir}} && cmake -DCMAKE_EXPORT_COMPILE_COMMANDS=1 ..)
    make -C {{build_dir}}

run: build
    (cd examples && {{build_dir}}/prg32-basic)

build-cartridge: ensure-prg32-env
    mkdir -p {{build_dir}}
    {{python_exe}} -u {{source_dir}}/hacks/build-cartridge.py {{source_dir}} {{build_dir}}

upload-cartridge: build-cartridge
    {{python_exe}} -u {{source_dir}}/hacks/upload-cartridge.py {{build_dir}}

ensure-prg32-env:
    @echo "IDF_HOME: {{ env("IDF_PYTHON_ENV_PATH") }}"
    @echo "PRG32_HOME: {{ env("PRG32_HOME") }}"
