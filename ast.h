#ifndef AST_H
#define AST_H

typedef enum {
    /* comandos */
    NODE_LIST, NODE_DECL, NODE_ASSIGN, NODE_READ, NODE_PRINT, NODE_PRINT_RAW,
    NODE_IF, NODE_IF_ELSE, NODE_WHILE, NODE_ARG,
    /* expressões */
    NODE_NUM, NODE_STR, NODE_VAR, NODE_ELEM,
    NODE_NEG, NODE_NOT, NODE_TERN,
    NODE_ADD, NODE_SUB, NODE_MUL, NODE_DIV, NODE_MOD,
    NODE_AND, NODE_OR,
    /* comparações: NODE_GT .. NODE_NE precisam ficar juntas */
    NODE_GT, NODE_LT, NODE_GE, NODE_LE, NODE_EQ, NODE_NE
} NodeKind;

typedef enum { TYPE_INT, TYPE_REAL, TYPE_STRING } ValueType;
typedef struct Ast Ast;

/* Uma posição de memória de uma variável (ou de um elemento de vetor). */
typedef struct {
    double number;
    char *text;
} Cell;

struct Ast {
    NodeKind kind;
    int line;
    Ast *left;
    Ast *right;
    Ast *otherwise;
    Ast *binding;   /* declaração a que este uso de variável se refere */
    char *name;     /* nome da variável ou texto de um literal string  */
    ValueType type;
    double value;   /* valor de um literal numérico                    */
    int size;       /* NODE_DECL: 0 = variável simples, >0 = vetor     */
    Cell *cells;    /* NODE_DECL: memória da variável (criada ao executar) */
};

Ast *ast_new(NodeKind kind, int line, Ast *left, Ast *right);
char *copy_name(const char *name);
void ast_free(Ast *node);
void ast_check(Ast *program);
void ast_run(Ast *program);
void ast_print(const Ast *node, int depth);
_Noreturn void report_error(int line, const char *format, ...);

#endif
