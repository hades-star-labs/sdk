# Builds, checks and runs everything in Docker: nothing runs on the host. The game's files are the user's own, named by
# GAME (a folder with libHs.App.Android.so, the names.tsv made from it, and the data tables in csv/).
#
#   make build                       the library, hslabs-selfcheck and the examples, into build/
#   make index GAME=<folder>         the name index of the library there: <folder>/names.tsv
#   make selfcheck GAME=<folder>     checks that build of the game against everything the SDK uses
#   make docs                        the reference, from the headers, into build/docs
#   make check                       the repository's own checks, and the C header as C
IMAGE       := hslabs/build:local
INDEX_IMAGE := hslabs/name-index:local
GAME        ?=
RUN         := docker run --rm --platform linux/arm64 --network none -v $(CURDIR):/src -w /src
GAME_RUN    := $(RUN) --tmpfs /tmp -v $(abspath $(GAME)):/game

.PHONY: image build test index selfcheck docs check clean output

image:
	docker build -q --platform linux/arm64 -t $(IMAGE) docker/build

# The image works as its own user (Termux's, uid 1000): build/ is made here and left writable to it, so a checkout
# owned by any user builds.
output:
	mkdir -p build && chmod a+rwx build

build: image output
	$(RUN) $(IMAGE) sh -c 'cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo >/dev/null && cmake --build build'

# The tests that need no game.
test: build
	$(RUN) $(IMAGE) ctest --test-dir build --output-on-failure

index:
	@test -n "$(GAME)" || { echo "GAME=<folder with libHs.App.Android.so>"; exit 2; }
	docker build -q -t $(INDEX_IMAGE) docker/name-index
	docker run --rm --network none -u $$(id -u):$$(id -g) -e TMPDIR=/tmp -v $(CURDIR)/tools/name-index:/name-index:ro \
	  -v $(abspath $(GAME)):/game $(INDEX_IMAGE) python3 -I /name-index/index.py /game/libHs.App.Android.so /game/names.tsv

selfcheck: build
	@test -n "$(GAME)" || { echo "GAME=<folder with libHs.App.Android.so, names.tsv and csv/>"; exit 2; }
	$(GAME_RUN) $(IMAGE) build/hslabs-selfcheck --library /game/libHs.App.Android.so --index /game/names.tsv --state /game

docs: image output
	$(RUN) $(IMAGE) doxygen docs/Doxyfile

# The stable tier stands apart: each of its headers compiles on its own without HSLABS_UNSTABLE.
STABLE_HEADERS := $(patsubst include/%,%,$(wildcard include/hslabs/*.hpp include/hslabs/common/*.hpp))

check: image
	sh tools/check-repo.sh
	$(RUN) $(IMAGE) sh -c 'for h in $(STABLE_HEADERS); do printf "#include <%s>\n" $$h | clang++ -x c++ -std=c++20 -Wall -Wextra -Werror -fsyntax-only -Iinclude - || exit 1; done'
	$(RUN) $(IMAGE) sh -c 'printf "#include <hslabs.h>\nint main(void) { return HSLABS_OK; }\n" | clang -x c -std=c99 -Wall -Wextra -Wpedantic -Werror -fsyntax-only -Iinclude -'

clean:
	rm -rf build
