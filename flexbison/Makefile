music: music.tab.c lex.yy.c
	gcc -o music music.tab.c lex.yy.c

music.tab.c: music.y
	bison -v -d music.y

lex.yy.c: music.l music.tab.c
	flex music.l

clean:
	rm -f music music.tab.c music.tab.h lex.yy.c music.output
