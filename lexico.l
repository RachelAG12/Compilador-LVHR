%option noyywrap noinput nounput never-interactive yylineno caseless nodefault
%x COMENT

%{
#include "sintatico.tab.h"

#include <errno.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define YY_USER_ACTION yylloc.first_line = yylloc.last_line = yylineno;

static double read_number(const char *text, int is_integer)
{
    errno = 0;
    double value = strtod(text, NULL);
    if (errno == ERANGE || !isfinite(value) ||
        (is_integer && value > 9007199254740991.0))
        report_error(yylineno, "Literal numérico fora do intervalo.");
    return value;
}

/* Remove as aspas do literal e converte \n, \t, \" e \\ . */
static char *read_text(const char *raw)
{
    size_t length = strlen(raw);
    char *text = copy_name(raw);
    size_t out = 0;

    for (size_t i = 1; i + 1 < length; i++) {
        char c = raw[i];
        if (c == '\\') {
            i++;
            switch (raw[i]) {
            case 'n': c = '\n'; break;
            case 't': c = '\t'; break;
            default:  c = raw[i]; break;
            }
        }
        text[out++] = c;
    }
    text[out] = '\0';
    return text;
}
%}

INTEGER [0-9]+
REAL    [0-9]+\.[0-9]*
ID      [a-z_][a-z_0-9]*

%%

"//"[^\r\n]*      { /* Comentário de linha. */ }
"/*"              { BEGIN(COMENT); }
<COMENT>"*/"      { BEGIN(INITIAL); }
<COMENT>(.|\n)    { /* Conteúdo do comentário de bloco. */ }
<COMENT><<EOF>>   { report_error(yylineno, "Comentário '/*' não foi fechado."); }

[ \t\r\n]+        { /* Espaços e quebras de linha. */ }

"SE"              { return IF; }
"SENAO"           { return ELSE; }
"repete"          { return WHILE; }
"escreva"         { return PRINT; }
"imprima"         { return PRINT_RAW; }
"leia"            { return READ; }
"var"             { return DECL; }
"int"             { return TIPO_INT; }
"float"           { return TIPO_FLOAT; }
"string"          { return TIPO_STRING; }
"e"               { return AND; }
"ou"              { return OR; }
"nao"|"!"         { return NOT; }

{ID}              { yylval.name = copy_name(yytext); return VARS; }
{INTEGER}         { yylval.number = read_number(yytext, 1); return INTEGER; }
{REAL}            { yylval.number = read_number(yytext, 0); return REAL; }
\"([^\"\\\r\n]|\\.)*\"  { yylval.name = read_text(yytext); return TEXTO; }
\"[^\"\r\n]*      { report_error(yylineno, "String não fechada (falta a aspa final)."); }

"&&"              { return AND; }
"||"              { return OR; }
">"               { yylval.comparison = NODE_GT; return CMP; }
"<"               { yylval.comparison = NODE_LT; return CMP; }
">="              { yylval.comparison = NODE_GE; return CMP; }
"<="              { yylval.comparison = NODE_LE; return CMP; }
"=="              { yylval.comparison = NODE_EQ; return CMP; }
"!="              { yylval.comparison = NODE_NE; return CMP; }
[-+()=/*{};%\[\],?:]  { return yytext[0]; }

<INITIAL><<EOF>>  { yylloc.first_line = yylloc.last_line = yylineno; return 0; }
.                 { report_error(yylineno, "Caractere inválido '%s'.", yytext); }

%%
