CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -pedantic
BISON = bison
FLEX = flex

.PHONY: all run clean
all: run

sintatico.tab.c sintatico.tab.h &: sintatico.y
	$(BISON) -Wall -d -o sintatico.tab.c sintatico.y

lex.yy.c: lexico.l sintatico.tab.h
	$(FLEX) -o $@ lexico.l

lvhr: sintatico.tab.c sintatico.tab.h lex.yy.c ast.c ast.h
	$(CC) $(CFLAGS) sintatico.tab.c lex.yy.c ast.c -o $@ -lm

run: lvhr teste.lvhr
	./lvhr teste.lvhr

clean:
	rm -f lvhr sintatico.tab.c sintatico.tab.h lex.yy.c
