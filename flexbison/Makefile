CC = gcc
CFLAGS = -Wall -Wextra -O2
GEN_CFLAGS = -Wall -O2
LDFLAGS = -lm

PASS_TESTS = test_cases/Success.txt \
             test_cases/unexpected_char.txt \
             test_cases/semantic_valid_mixed.txt \
             test_cases/semantic_valid_6_8.txt

FAIL_TESTS = test_cases/eof.txt \
             test_cases/eof_past.txt \
             test_cases/syntax_pitch.txt \
             test_cases/temp.txt \
             test_cases/semantic_measure_long.txt \
             test_cases/semantic_measure_short.txt \
             test_cases/semantic_bad_duration.txt \
             test_cases/semantic_bad_time_sig.txt \
             test_cases/semantic_bad_tempo.txt \
             test_cases/semantic_bad_key.txt \
             test_cases/semantic_bad_octave.txt \
             test_cases/semantic_multi_errors.txt

OBJS = music.tab.o lex.yy.o ir.o audio.o midi.o

.PHONY: test test-parser test-audio clean

music: $(OBJS)
	$(CC) -o music $(OBJS) $(LDFLAGS)

music.tab.c music.tab.h: music.y
	bison -v -d music.y

lex.yy.c: music.l music.tab.h
	flex music.l

music.tab.o: music.tab.c ir.h audio.h midi.h
	$(CC) $(GEN_CFLAGS) -c music.tab.c

lex.yy.o: lex.yy.c music.tab.h
	$(CC) $(GEN_CFLAGS) -c lex.yy.c

ir.o: ir.c ir.h
	$(CC) $(CFLAGS) -c ir.c

audio.o: audio.c audio.h ir.h
	$(CC) $(CFLAGS) -c audio.c

midi.o: midi.c midi.h ir.h
	$(CC) $(CFLAGS) -c midi.c

test: test-parser test-audio

test-parser: music
	@passed=0; failed=0; \
	for f in $(PASS_TESTS); do \
		if ./music < "$$f" >/dev/null 2>&1; then \
			echo "PASS (expected ok):  $$f"; \
			passed=$$((passed + 1)); \
		else \
			echo "FAIL (expected ok):  $$f"; \
			./music < "$$f" >/dev/null || true; \
			failed=$$((failed + 1)); \
		fi; \
	done; \
	for f in $(FAIL_TESTS); do \
		if ./music < "$$f" >/dev/null 2>&1; then \
			echo "FAIL (expected err): $$f"; \
			failed=$$((failed + 1)); \
		else \
			echo "PASS (expected err): $$f"; \
			passed=$$((passed + 1)); \
		fi; \
	done; \
	echo "Parser/Semantic Results: $$passed passed, $$failed failed"; \
	test $$failed -eq 0

test-audio: music
	python3 test_audio.py

clean:
	rm -f music $(OBJS) music.tab.c music.tab.h lex.yy.c music.output
