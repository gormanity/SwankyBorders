FILES = src/main.c src/parse.c src/mach.c src/hashtable.c src/events.c src/windows.c src/border.c src/animation.c 
LIBS = -framework AppKit -framework CoreVideo -F/System/Library/PrivateFrameworks/ -framework SkyLight

all: | bin
	clang -std=c99 -O3 -g $(FILES) -o bin/borders $(LIBS)

debug: | bin
	clang -std=c99 -O0 -g -DDEBUG $(FILES) -o bin/debug $(LIBS)

asan: | bin
	clang -std=c99 -Wall -g -fsanitize=address -fsanitize=undefined -fno-omit-frame-pointer -g $(FILES) -o bin/debug $(LIBS)
	./bin/debug

bin:
	mkdir bin

clean:
	rm -rf bin

.PHONY: test
test: | bin
	clang -std=c99 -g -fsanitize=address,undefined -fno-sanitize-recover=all tests/regression.c tests/animation.c $(filter-out src/main.c src/animation.c,$(FILES)) -o bin/regression $(LIBS)
	./bin/regression

# Requires an interactive macOS session. Opens a temporary test window.
.PHONY: test-live
test-live:
	bash tests/live.sh

.PHONY: package
package: | bin
	bash tools/package.sh

.PHONY: release-binary
release-binary:
	clang -std=c99 -O3 -arch $(ARCH) $(FILES) -o "$(OUTPUT)" $(LIBS)
