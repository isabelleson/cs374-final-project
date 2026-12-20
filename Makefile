CC         = gcc
BUILD      = build
BIN        = $(BUILD)/music
CFLAGS     = -Wall -Wextra -O2 -Isrc -I$(BUILD)
GEN_CFLAGS = -Wall -O2 -Isrc -I$(BUILD)
LDFLAGS    = -lm

OBJS = $(BUILD)/main.o \
       $(BUILD)/music.tab.o \
       $(BUILD)/lex.yy.o \
       $(BUILD)/ir.o \
       $(BUILD)/audio.o \
       $(BUILD)/midi.o

PASS_TESTS = $(sort $(wildcard tests/valid/*.mus examples/*.mus))
FAIL_TESTS = $(sort $(wildcard tests/syntax_errors/*.mus tests/semantic_errors/*.mus))

.PHONY: all test test-parser test-audio clean

all: $(BIN)

$(BUILD):
	mkdir -p $(BUILD)

$(BIN): $(OBJS)
	$(CC) -o $@ $(OBJS) $(LDFLAGS)

$(BUILD)/music.tab.c: src/music.y | $(BUILD)
	bison -v -d -o $@ $<

$(BUILD)/music.tab.h: $(BUILD)/music.tab.c

$(BUILD)/lex.yy.c: src/music.l $(BUILD)/music.tab.h | $(BUILD)
	flex -o $@ $<

$(BUILD)/music.tab.o: $(BUILD)/music.tab.c src/ir.h src/parser.h
	$(CC) $(GEN_CFLAGS) -c $< -o $@

$(BUILD)/lex.yy.o: $(BUILD)/lex.yy.c $(BUILD)/music.tab.h
	$(CC) $(GEN_CFLAGS) -c $< -o $@

$(BUILD)/main.o: src/main.c src/ir.h src/audio.h src/midi.h src/parser.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/ir.o: src/ir.c src/ir.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/audio.o: src/audio.c src/audio.h src/ir.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/midi.o: src/midi.c src/midi.h src/ir.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

test: test-parser test-audio

test-parser: $(BIN)
	@passed=0; failed=0; \
	for f in $(PASS_TESTS); do \
		if ./$(BIN) < "$$f" >/dev/null 2>&1; then \
			echo "PASS (expected ok):  $$f"; \
			passed=$$((passed + 1)); \
		else \
			echo "FAIL (expected ok):  $$f"; \
			./$(BIN) < "$$f" >/dev/null || true; \
			failed=$$((failed + 1)); \
		fi; \
	done; \
	for f in $(FAIL_TESTS); do \
		if ./$(BIN) < "$$f" >/dev/null 2>&1; then \
			echo "FAIL (expected err): $$f"; \
			failed=$$((failed + 1)); \
		else \
			echo "PASS (expected err): $$f"; \
			passed=$$((passed + 1)); \
		fi; \
	done; \
	echo "Parser/Semantic Results: $$passed passed, $$failed failed"; \
	test $$failed -eq 0

test-audio: $(BIN)
	python3 tests/test_audio.py

clean:
	rm -rf $(BUILD)
