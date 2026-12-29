# SPDX-License-Identifier: MIT
# `make check` runs everything that needs no root, inside a Linux container.
IMG := enl-dev
RUN := docker run --rm --privileged -v "$(CURDIR)":/src -w /src $(IMG)
JOBS ?= 4

build:
	cmake -S . -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo && cmake --build build -j$(JOBS)
test: build
	ctest --test-dir build --output-on-failure
asan:
	cmake -S . -B build-asan -DENL_SANITIZE=address,undefined && cmake --build build-asan -j$(JOBS)
	ctest --test-dir build-asan --output-on-failure
tsan:
	cmake -S . -B build-tsan -DENL_SANITIZE=thread && cmake --build build-tsan -j$(JOBS)
	ctest --test-dir build-tsan --output-on-failure
fuzz:
	CC=clang CXX=clang++ cmake -S . -B build-fuzz -DENL_FUZZ=ON -DENL_TESTS=OFF && cmake --build build-fuzz --target fuzz_parser -j$(JOBS)
	mkdir -p build-fuzz/corpus && ./build-fuzz/fuzz_parser -max_total_time=60 build-fuzz/corpus fuzz/corpus
lint:
	cmake -S . -B build-lint -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ >/dev/null
	clang-tidy -p build-lint --warnings-as-errors='*' src/*.c src/*.cpp apps/*.cpp apps/*.c
	cppcheck --error-exitcode=1 --enable=warning,performance,portability --inline-suppr --suppress=missingIncludeSystem --suppress=normalCheckLevelMaxBranches -Iinclude src apps
scenarios: build asan tsan
	scripts/run_scenarios.sh
bench: build
	python3 scripts/bench.py
check: test scenarios lint

docker-image:
	docker build -t $(IMG) docker
docker-%: docker-image
	$(RUN) make $*
clean:
	rm -rf build build-*
.PHONY: build test asan tsan fuzz lint scenarios bench check docker-image clean
qemu:
	scripts/qemu_test.sh
gdb:
	scripts/qemu_test.sh gdb
