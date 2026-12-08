%code requires {
#include "ast.h"
}

%code {
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern FILE *yyin;
int yylex(void);
int yylex_destroy(void);
void yyerror(const char *message);

static Ast *root;

static Ast *named_node(NodeKind kind, int line, char *name, Ast *value)
{
    Ast *node = ast_new(kind, line, value, NULL);
    node->name = name;
    return node;
}

static Ast *declaration(int line, char *name, ValueType type, int size)
{
    Ast *node = named_node(NODE_DECL, line, name, NULL);
    node->type = type;
    node->size = size;
    return node;
}

static Ast *number(int line, double value, ValueType type)
{
    Ast *node = ast_new(NODE_NUM, line, NULL, NULL);
    node->value = value;
    node->type = type;
    return node;
}

static Ast *text(int line, char *value)
{
    Ast *node = named_node(NODE_STR, line, value, NULL);
    node->type = TYPE_STRING;
    return node;
}

static int array_length(double value, int line)
{
    if (value < 1 || value > 1000000)
        report_error(line, "Tamanho de vetor inválido (use de 1 a 1000000).");
    return (int)value;
}

static int has_extension(const char *path)
{
    size_t length = strlen(path);
    return length > 5 && strcmp(path + length - 5, ".lvhr") == 0;
}
}

%locations
%define parse.error detailed
%define parse.lac full

%union {
    double number;
    NodeKind comparison;
    ValueType type;
    char *name;
    Ast *node;
}

%token <name> VARS "identificador" TEXTO "texto entre aspas"
%token <number> INTEGER "número inteiro" REAL "número real"
%token <comparison> CMP "operador de comparação"
%token IF "SE" ELSE "SENAO" PRINT "escreva" PRINT_RAW "imprima"
%token READ "leia" WHILE "repete"
%token DECL "var" TIPO_INT "int" TIPO_FLOAT "float" TIPO_STRING "string"
%token AND "e" OR "ou" NOT "nao"

/* Da menor para a maior precedência */
%right '?' ':'
%left OR
%left AND
%precedence NOT
%nonassoc CMP
%left '+' '-'
%left '*' '/' '%'
%precedence UNARY_MINUS

%type <node> statements statement block expression arg_list
%type <type> type_name
%destructor { free($$); } <name>
%destructor { ast_free($$); } <node>

%%

program:
    statements { root = $1; }
;

statements:
    %empty { $$ = NULL; }
  | statements statement {
        $$ = $1 ? ast_new(NODE_LIST, @2.first_line, $1, $2) : $2;
    }
  | statements ';' { $$ = $1; }
;

block:
    '{' statements '}' { $$ = $2; }
;

type_name:
    DECL         { $$ = TYPE_REAL; }
  | TIPO_INT     { $$ = TYPE_INT; }
  | TIPO_FLOAT   { $$ = TYPE_REAL; }
  | TIPO_STRING  { $$ = TYPE_STRING; }
;

statement:
    type_name VARS {
        $$ = declaration(@1.first_line, $2, $1, 0);
    }
  | type_name VARS '[' INTEGER ']' {
        $$ = declaration(@1.first_line, $2, $1, array_length($4, @4.first_line));
    }
  | VARS '=' expression {
        $$ = named_node(NODE_ASSIGN, @1.first_line, $1, $3);
    }
  | VARS '[' expression ']' '=' expression {
        $$ = named_node(NODE_ASSIGN, @1.first_line, $1, $6);
        $$->right = $3;
    }
  | READ '(' VARS ')' {
        $$ = named_node(NODE_READ, @1.first_line, $3, NULL);
    }
  | READ '(' VARS '[' expression ']' ')' {
        $$ = named_node(NODE_READ, @1.first_line, $3, NULL);
        $$->right = $5;
    }
  | PRINT '(' arg_list ')' { $$ = ast_new(NODE_PRINT, @1.first_line, $3, NULL); }
  | PRINT_RAW '(' arg_list ')' { $$ = ast_new(NODE_PRINT_RAW, @1.first_line, $3, NULL); }
  | IF '(' expression ')' block { $$ = ast_new(NODE_IF, @1.first_line, $3, $5); }
  | IF '(' expression ')' block ELSE block {
        $$ = ast_new(NODE_IF_ELSE, @1.first_line, $3, $5);
        $$->otherwise = $7;
    }
  | WHILE '(' expression ')' block { $$ = ast_new(NODE_WHILE, @1.first_line, $3, $5); }
;

arg_list:
    expression {
        $$ = ast_new(NODE_ARG, @1.first_line, $1, NULL);
    }
  | expression ',' arg_list {
        $$ = ast_new(NODE_ARG, @1.first_line, $1, $3);
    }
;

expression:
    INTEGER { $$ = number(@1.first_line, $1, TYPE_INT); }
  | REAL { $$ = number(@1.first_line, $1, TYPE_REAL); }
  | TEXTO { $$ = text(@1.first_line, $1); }
  | VARS { $$ = named_node(NODE_VAR, @1.first_line, $1, NULL); }
  | VARS '[' expression ']' { $$ = named_node(NODE_ELEM, @1.first_line, $1, $3); }
  | '(' expression ')' { $$ = $2; }
  | '-' expression %prec UNARY_MINUS { $$ = ast_new(NODE_NEG, @1.first_line, $2, NULL); }
  | NOT expression { $$ = ast_new(NODE_NOT, @1.first_line, $2, NULL); }
  | expression '+' expression { $$ = ast_new(NODE_ADD, @2.first_line, $1, $3); }
  | expression '-' expression { $$ = ast_new(NODE_SUB, @2.first_line, $1, $3); }
  | expression '*' expression { $$ = ast_new(NODE_MUL, @2.first_line, $1, $3); }
  | expression '/' expression { $$ = ast_new(NODE_DIV, @2.first_line, $1, $3); }
  | expression '%' expression { $$ = ast_new(NODE_MOD, @2.first_line, $1, $3); }
  | expression CMP expression { $$ = ast_new($2, @2.first_line, $1, $3); }
  | expression AND expression { $$ = ast_new(NODE_AND, @2.first_line, $1, $3); }
  | expression OR expression { $$ = ast_new(NODE_OR, @2.first_line, $1, $3); }
  | expression '?' expression ':' expression {
        $$ = ast_new(NODE_TERN, @2.first_line, $1, $3);
        $$->otherwise = $5;
    }
;

%%

void yyerror(const char *message)
{
    fprintf(stderr, "Linha %d: erro sintático (%s).\n", yylloc.first_line, message);
}

int main(int argc, char **argv)
{
    int show_ast = 0;

    if (argc == 3 && strcmp(argv[2], "--ast") == 0)
        show_ast = 1;
    else if (argc != 2) {
        fprintf(stderr, "LVH+R - compilador/interpretador\n"
                        "Uso: %s programa.lvhr [--ast]\n", argv[0]);
        return EXIT_FAILURE;
    }

    const char *path = argv[1];
    if (!has_extension(path)) {
        fprintf(stderr, "Erro: programas LVH+R devem ter a extensão .lvhr\n");
        return EXIT_FAILURE;
    }
    yyin = fopen(path, "r");
    if (!yyin) {
        perror(path);
        return EXIT_FAILURE;
    }

    int status = yyparse();
    fclose(yyin);
    yylex_destroy();
    if (status != 0) {
        ast_free(root);
        return EXIT_FAILURE;
    }

    ast_check(root);
    if (show_ast)
        ast_print(root, 0);
    else
        ast_run(root);
    ast_free(root);
    return EXIT_SUCCESS;
}
