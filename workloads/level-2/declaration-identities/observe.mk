# Link observers beside disposable builds only. Reuse both regular objects.
include Makefile
probe := build/identity
trace := $(probe)/observe.o
wrap := -Wl,--wrap=cod_sha256

$(trace): workloads/level-2/declaration-identities/observe.c
	@mkdir -p $(probe)/bin
	@test -L $(probe)/lib || ln -s ../lib $(probe)/lib
	"$(clang)" $(includes) $(cflags) -c $< -o $@

$(probe)/bin/first: build/first/driver.o build/first/cod_providers.o $(providers) $(trace) $(archives)
	"$(clang)" $^ $(link_flags) $(llvm_libs) $(wrap) -o $@

$(probe)/bin/second: build/second/driver.o build/second/cod_providers.o $(providers) $(trace) $(archives)
	"$(clang)" $^ $(link_flags) $(llvm_libs) $(wrap) -o $@

$(probe)/bin/trusted: seed/main.cc $(trace) build/native/cod_sha256.o $(seed)
	"$(CXX)" -std=c++20 -O1 -Iseed/shared -Iseed/shared/include -I"$(prefix)/include" $< \
		$(trace) build/native/cod_sha256.o $(link_flags) -lclang-cpp $(llvm_libs) $(wrap) -o $@
