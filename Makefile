CC = clang
FLAGS = --target=wasm32 -O3 -ffast-math -fno-math-errno -msimd128 -mbulk-memory -nostdlib -Wall -Wextra \
        -Wl,--no-entry -Wl,-z,stack-size=262144

web/nocturnia.wasm: $(wildcard src/*.c) $(wildcard src/*.h) Makefile
	$(CC) $(FLAGS) -o $@ $(wildcard src/*.c)

test: web/nocturnia.wasm
	node test/city.mjs
	@if [ -f test/car.mjs ]; then node test/car.mjs; fi

serve: web/nocturnia.wasm
	python3 -m http.server 8080 --directory web

.PHONY: test serve
