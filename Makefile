.DEFAULT_GOAL := bootstrap
.DELETE_ON_ERROR:

prefix := $(CURDIR)/.deps/llvm
ifeq ($(origin CXX),default)
CXX := $(prefix)/bin/clang++
endif
clang := $(prefix)/bin/clang
ar := $(prefix)/bin/llvm-ar
llvm_config := $(prefix)/bin/llvm-config
llvm_libs = $(shell "$(llvm_config)" --link-shared --libs core analysis native bitwriter)
link_flags := -L"$(prefix)/lib" -Wl,-rpath,"$(prefix)/lib"
shared := booter/shared
includes := -I$(shared) -I$(shared)/include -I"$(prefix)/include"
cflags := -std=c11 -O1 -Wall -Wextra -Werror -pedantic-errors -MMD -MP
entry := booter/cod/__main__.cod
cod_sources := $(shell find booter/cod booter/library -type d -o -name '*.cod')
seed := build/bin/cod-seed
booter := build/bin/cod-booter
checked := build/checked/bin/cod-booter
runtime := build/lib/libcod-runtime.a
bridge := build/lib/libcod-llvm.a
archives := $(runtime) $(bridge)
providers := $(patsubst booter/native/%.c,build/native/%.o,$(wildcard booter/native/*.c))
seed_outputs := $(addprefix build/first/,driver.bc cod_providers.h cod_providers.c)
checked_outputs := $(addprefix build/second/,driver.o cod_providers.h cod_providers.c)

.PHONY: bootstrap selfcheck bootstrap-ir
bootstrap: $(booter)
bootstrap-ir: build/first/driver.ll build/second/driver.ll
selfcheck: $(checked)
	cmp build/first/cod_providers.h build/second/cod_providers.h
	cmp build/first/cod_providers.c build/second/cod_providers.c

build/lib/cod:
	@mkdir -p $(@D)
	ln -s ../../booter/library $@

build/bin/clang:
	@mkdir -p $(@D)
	ln -s ../../.deps/llvm/bin/clang $@

$(seed): seed/main.cc build/native/cod_sha256.o Makefile .deps/installed.explicit | build/lib/cod
	@mkdir -p $(@D)
	"$(CXX)" -std=c++20 -O1 -MMD -MP -Iseed/shared -Iseed/shared/include -I"$(prefix)/include" $< \
		build/native/cod_sha256.o $(link_flags) -lclang-cpp $(llvm_libs) -o $@

$(runtime): build/native/cod_lang_runtime.o
	@mkdir -p $(@D)
	"$(ar)" rcs $@ $^

build/native/cod_lang_runtime.o: $(shared)/runtime/cod_lang_runtime.c Makefile .deps/installed.explicit
	@mkdir -p $(@D)
	"$(clang)" $(includes) $(cflags) -c $< -o $@

build/native/cod_sha256.o: $(shared)/native/llvm/cod_sha256.cc Makefile .deps/installed.explicit
	@mkdir -p $(@D)
	"$(CXX)" -std=c++20 -O1 -fno-exceptions -MMD -MP $(includes) -c $< -o $@

$(bridge): build/native/cod_sha256.o build/native/cod_llvm_commands.o build/native/cod_llvm_object.o
	@mkdir -p $(@D)
	"$(ar)" rcs $@ $^

build/native/cod_llvm_%.o: $(shared)/native/llvm/cod_llvm_%.c Makefile .deps/installed.explicit
	@mkdir -p $(@D)
	"$(clang)" $(includes) $(cflags) -c $< -o $@

$(seed_outputs) &: $(seed) $(cod_sources) Makefile
	@mkdir -p build/first
	$(seed) --translate $(entry) --emit-c-provider build/first --emit-bc build/first/driver.bc

build/first/driver.o: build/first/driver.bc Makefile
	"$(clang)" -O1 -c $< -o $@

# Only the seed retains bitcode. Ask the booter to stop at the verified
# module when a textual dump of the checked driver is requested.
build/first/driver.ll: build/first/driver.bc
	"$(prefix)/bin/llvm-dis" $< -o $@

build/second/driver.ll: $(booter) $(cod_sources) Makefile
	@mkdir -p $(@D)
	$(booter) --emit-llvm $(entry) $@

build/native/%.o: booter/native/%.c build/first/cod_providers.h Makefile
	@mkdir -p $(@D)
	"$(clang)" $(includes) -Ibuild/first $(cflags) -c $< -o $@

build/%/cod_providers.o: build/%/cod_providers.c build/%/cod_providers.h Makefile
	"$(clang)" $(includes) $(cflags) -c $< -o $@

$(booter): build/first/driver.o build/first/cod_providers.o $(providers) $(archives) | build/bin/clang
	"$(clang)" $^ $(link_flags) $(llvm_libs) -o $@

$(checked_outputs) &: $(booter) $(cod_sources) Makefile
	@mkdir -p build/second
	$(booter) --check-declarations $(entry)
	$(booter) $(entry) build/second/driver.o
	$(booter) --emit-c-provider $(entry) build/second
	cmp build/first/cod_providers.h build/second/cod_providers.h

$(checked): build/second/driver.o build/second/cod_providers.o $(providers) $(archives) | build/checked/lib build/checked/bin/clang
	"$(clang)" $^ $(link_flags) $(llvm_libs) -o $@

build/checked/lib:
	@mkdir -p $(@D)
	ln -s ../lib $@

build/checked/bin/clang:
	@mkdir -p $(@D)
	ln -s ../../bin/clang $@

-include $(wildcard build/bin/*.d build/native/*.d build/first/*.d build/second/*.d)
