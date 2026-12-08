#include "ast.h"

#include <errno.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct Symbol {
    Ast *declaration;
    struct Symbol *next;
} Symbol;

typedef struct Scope {
    Symbol *symbols;
    const struct Scope *parent;
} Scope;

/* Resultado da avaliação de uma expressão. */
typedef struct {
    ValueType type;
    double number;
    const char *text;
} Value;

#define MAX_EXACT_INT 9007199254740991LL

_Noreturn void report_error(int line, const char *format, ...)
{
    va_list args;
    fprintf(stderr, "Linha %d: ", line);
    va_start(args, format);
    vfprintf(stderr, format, args);
    va_end(args);
    fputc('\n', stderr);
    exit(EXIT_FAILURE);
}

static void *allocate(size_t size)
{
    void *memory = calloc(1, size);
    if (!memory) {
        fputs("Memória insuficiente.\n", stderr);
        exit(EXIT_FAILURE);
    }
    return memory;
}

char *copy_name(const char *name)
{
    size_t size = strlen(name) + 1;
    char *copy = allocate(size);
    memcpy(copy, name, size);
    return copy;
}

Ast *ast_new(NodeKind kind, int line, Ast *left, Ast *right)
{
    Ast *node = allocate(sizeof *node);
    node->kind = kind;
    node->line = line;
    node->left = left;
    node->right = right;
    return node;
}

static void free_cells(Ast *decl)
{
    if (!decl->cells)
        return;
    int count = decl->size > 0 ? decl->size : 1;
    for (int i = 0; i < count; i++)
        free(decl->cells[i].text);
    free(decl->cells);
    decl->cells = NULL;
}

void ast_free(Ast *node)
{
    if (!node)
        return;
    ast_free(node->left);
    ast_free(node->right);
    ast_free(node->otherwise);
    free_cells(node);
    free(node->name);
    free(node);
}

/* ------------------------------------------------------------------ */
/* Impressão da árvore (opção --ast)                                   */
/* ------------------------------------------------------------------ */

static const char *const kind_names[] = {
    "LISTA", "DECL", "ATRIBUICAO", "LEIA", "ESCREVA", "IMPRIMA",
    "SE", "SE_SENAO", "REPETE", "ARG",
    "NUM", "TEXTO", "VAR", "ELEMENTO",
    "NEGATIVO", "NAO", "TERNARIO",
    "+", "-", "*", "/", "%",
    "E", "OU",
    ">", "<", ">=", "<=", "==", "!="
};

static const char *type_name(ValueType type)
{
    return type == TYPE_INT ? "int" : type == TYPE_REAL ? "float" : "string";
}

void ast_print(const Ast *node, int depth)
{
    if (!node)
        return;
    /* Listas de comandos e de argumentos são mostradas "achatadas". */
    if (node->kind == NODE_LIST || node->kind == NODE_ARG) {
        ast_print(node->left, depth);
        ast_print(node->right, depth);
        return;
    }
    printf("%*s%s", depth * 2, "", kind_names[node->kind]);
    switch (node->kind) {
    case NODE_NUM:
        if (node->type == TYPE_INT)
            printf(" %.0f", node->value);
        else
            printf(" %g", node->value);
        break;
    case NODE_STR:
        printf(" \"%s\"", node->name);
        break;
    case NODE_DECL:
        printf(" %s %s", type_name(node->type), node->name);
        if (node->size > 0)
            printf("[%d]", node->size);
        break;
    case NODE_VAR: case NODE_ELEM: case NODE_ASSIGN: case NODE_READ:
        printf(" %s", node->name);
        break;
    default:
        break;
    }
    putchar('\n');
    ast_print(node->left, depth + 1);
    ast_print(node->right, depth + 1);
    ast_print(node->otherwise, depth + 1);
}

/* ------------------------------------------------------------------ */
/* Análise semântica                                                   */
/* ------------------------------------------------------------------ */

static Ast *lookup(const Scope *scope, const char *name)
{
    for (; scope; scope = scope->parent) {
        for (const Symbol *entry = scope->symbols; entry; entry = entry->next) {
            if (strcmp(entry->declaration->name, name) == 0)
                return entry->declaration;
        }
    }
    return NULL;
}

static void bind(Ast *node, const Scope *scope)
{
    node->binding = lookup(scope, node->name);
    if (!node->binding)
        report_error(node->line, "Variável '%s' não declarada.", node->name);
}

static ValueType check_expression(Ast *node, const Scope *scope);

static void require_number(int line, ValueType type, const char *what)
{
    if (type == TYPE_STRING)
        report_error(line, "%s não aceita string; use um número.", what);
}

/* Confere o uso 'nome[índice]' (index != NULL) ou 'nome' (index == NULL). */
static void check_target(Ast *node, Ast *index, const Scope *scope)
{
    bind(node, scope);
    if (index) {
        if (node->binding->size == 0)
            report_error(node->line, "'%s' não é um vetor.", node->name);
        if (check_expression(index, scope) != TYPE_INT)
            report_error(node->line, "O índice de '%s' deve ser inteiro.", node->name);
    } else if (node->binding->size > 0) {
        report_error(node->line, "'%s' é um vetor; use %s[posição].", node->name, node->name);
    }
}

static ValueType check_expression(Ast *node, const Scope *scope)
{
    ValueType left, right, other;

    switch (node->kind) {
    case NODE_NUM:
        break;
    case NODE_STR:
        node->type = TYPE_STRING;
        break;
    case NODE_VAR:
        check_target(node, NULL, scope);
        node->type = node->binding->type;
        break;
    case NODE_ELEM:
        check_target(node, node->left, scope);
        node->type = node->binding->type;
        break;
    case NODE_NEG:
        node->type = check_expression(node->left, scope);
        require_number(node->line, node->type, "O sinal '-'");
        break;
    case NODE_NOT:
        require_number(node->line, check_expression(node->left, scope), "O operador 'nao'");
        node->type = TYPE_INT;
        break;
    case NODE_TERN:
        require_number(node->line, check_expression(node->left, scope), "A condição do '?'");
        right = check_expression(node->right, scope);
        other = check_expression(node->otherwise, scope);
        if ((right == TYPE_STRING) != (other == TYPE_STRING))
            report_error(node->line, "Os dois lados do '?:' precisam ter tipos compatíveis.");
        if (right == TYPE_STRING)
            node->type = TYPE_STRING;
        else
            node->type = right == TYPE_REAL || other == TYPE_REAL ? TYPE_REAL : TYPE_INT;
        break;
    default:
        left = check_expression(node->left, scope);
        right = check_expression(node->right, scope);
        if (node->kind >= NODE_GT && node->kind <= NODE_NE) {
            if ((left == TYPE_STRING) != (right == TYPE_STRING))
                report_error(node->line, "Não é possível comparar string com número.");
            node->type = TYPE_INT;
        } else if (node->kind == NODE_AND || node->kind == NODE_OR) {
            require_number(node->line, left, "Operador lógico");
            require_number(node->line, right, "Operador lógico");
            node->type = TYPE_INT;
        } else if (node->kind == NODE_MOD) {
            if (left != TYPE_INT || right != TYPE_INT)
                report_error(node->line, "O operador '%%' exige dois valores int.");
            node->type = TYPE_INT;
        } else {
            require_number(node->line, left, "Operação aritmética");
            require_number(node->line, right, "Operação aritmética");
            node->type = left == TYPE_REAL || right == TYPE_REAL ? TYPE_REAL : TYPE_INT;
        }
        break;
    }
    return node->type;
}

static void check_condition(Ast *node, const Scope *scope)
{
    require_number(node->line, check_expression(node, scope), "A condição");
}

static void check_block(Ast *node, const Scope *parent);

static void check_statements(Ast *node, Scope *scope)
{
    if (!node)
        return;

    switch (node->kind) {
    case NODE_LIST:
        check_statements(node->left, scope);
        check_statements(node->right, scope);
        break;
    case NODE_DECL: {
        Scope local = {scope->symbols, NULL};
        if (lookup(&local, node->name))
            report_error(node->line, "Variável '%s' já declarada neste bloco.", node->name);
        Symbol *entry = allocate(sizeof *entry);
        entry->declaration = node;
        entry->next = scope->symbols;
        scope->symbols = entry;
        break;
    }
    case NODE_ASSIGN: {
        check_target(node, node->right, scope);
        ValueType value = check_expression(node->left, scope);
        ValueType target = node->binding->type;
        if ((value == TYPE_STRING) != (target == TYPE_STRING))
            report_error(node->line, "Tipos incompatíveis na atribuição a '%s' (string x número).", node->name);
        if (value == TYPE_REAL && target == TYPE_INT)
            report_error(node->line, "Não é possível atribuir um real à variável int '%s'.", node->name);
        break;
    }
    case NODE_READ:
        check_target(node, node->right, scope);
        break;
    case NODE_PRINT:
    case NODE_PRINT_RAW:
        for (Ast *arg = node->left; arg; arg = arg->right)
            check_expression(arg->left, scope);
        break;
    case NODE_IF:
    case NODE_IF_ELSE:
    case NODE_WHILE:
        check_condition(node->left, scope);
        check_block(node->right, scope);
        check_block(node->otherwise, scope);
        break;
    default:
        abort();
    }
}

static void check_block(Ast *node, const Scope *parent)
{
    Scope scope = {NULL, parent};
    check_statements(node, &scope);
    while (scope.symbols) {
        Symbol *entry = scope.symbols;
        scope.symbols = entry->next;
        free(entry);
    }
}

void ast_check(Ast *program)
{
    check_block(program, NULL);
}

/* ------------------------------------------------------------------ */
/* Execução                                                            */
/* ------------------------------------------------------------------ */

static Value evaluate(const Ast *node);

/* Localiza a memória de 'nome' ou 'nome[índice]' (index == NULL se simples). */
static Cell *cell_of(const Ast *use, const Ast *index)
{
    Ast *decl = use->binding;
    int position = 0;

    if (decl->size > 0) {
        double raw = evaluate(index).number;
        if (raw != trunc(raw) || raw < 0 || raw >= decl->size)
            report_error(use->line, "Índice %g fora do vetor '%s' (tamanho %d).",
                         raw, decl->name, decl->size);
        position = (int)raw;
    }
    return &decl->cells[position];
}

static Value evaluate(const Ast *node)
{
    Value result = {node->type, 0, NULL};
    Value left, right;
    double number;

    switch (node->kind) {
    case NODE_NUM:
        result.number = node->value;
        return result;
    case NODE_STR:
        result.text = node->name;
        return result;
    case NODE_VAR:
    case NODE_ELEM: {
        const Cell *cell = cell_of(node, node->kind == NODE_ELEM ? node->left : NULL);
        result.number = cell->number;
        result.text = cell->text;
        return result;
    }
    case NODE_NEG:
        result.number = -evaluate(node->left).number;
        return result;
    case NODE_NOT:
        result.number = evaluate(node->left).number == 0;
        return result;
    case NODE_AND:
        result.number = evaluate(node->left).number != 0 && evaluate(node->right).number != 0;
        return result;
    case NODE_OR:
        result.number = evaluate(node->left).number != 0 || evaluate(node->right).number != 0;
        return result;
    case NODE_TERN:
        result = evaluate(evaluate(node->left).number != 0 ? node->right : node->otherwise);
        result.type = node->type;
        return result;
    default:
        break;
    }

    left = evaluate(node->left);
    right = evaluate(node->right);

    if (left.type == TYPE_STRING) {   /* só comparações chegam aqui */
        int order = strcmp(left.text, right.text);
        switch (node->kind) {
        case NODE_GT: result.number = order > 0; break;
        case NODE_LT: result.number = order < 0; break;
        case NODE_GE: result.number = order >= 0; break;
        case NODE_LE: result.number = order <= 0; break;
        case NODE_EQ: result.number = order == 0; break;
        case NODE_NE: result.number = order != 0; break;
        default: abort();
        }
        return result;
    }

    switch (node->kind) {
    case NODE_ADD: number = left.number + right.number; break;
    case NODE_SUB: number = left.number - right.number; break;
    case NODE_MUL: number = left.number * right.number; break;
    case NODE_DIV:
        if (right.number == 0)
            report_error(node->line, "Divisão por zero.");
        number = left.number / right.number;
        if (node->type == TYPE_INT)
            number = trunc(number);
        break;
    case NODE_MOD:
        if (right.number == 0)
            report_error(node->line, "Divisão por zero.");
        number = fmod(left.number, right.number);
        break;
    case NODE_GT: result.number = left.number > right.number; return result;
    case NODE_LT: result.number = left.number < right.number; return result;
    case NODE_GE: result.number = left.number >= right.number; return result;
    case NODE_LE: result.number = left.number <= right.number; return result;
    case NODE_EQ: result.number = left.number == right.number; return result;
    case NODE_NE: result.number = left.number != right.number; return result;
    default: abort();
    }

    if (!isfinite(number))
        report_error(node->line, "Resultado numérico fora do intervalo.");
    if (node->type == TYPE_INT && fabs(number) > MAX_EXACT_INT)
        report_error(node->line, "Resultado inteiro fora do intervalo.");
    result.number = number;
    return result;
}

static void print_value(Value value)
{
    if (value.type == TYPE_STRING) {
        fputs(value.text, stdout);
    } else if (value.type == TYPE_INT) {
        printf("%.0f", value.number + 0.0);   /* "+ 0.0" evita imprimir -0 */
    } else {
        printf("%.2f", value.number);
    }
}

static void read_into(const Ast *node)
{
    Cell *cell = cell_of(node, node->right);
    ValueType type = node->binding->type;

    if (type == TYPE_STRING) {
        char buffer[256];
        if (scanf(" %255[^\n]", buffer) != 1)
            report_error(node->line, "Não foi possível ler um texto.");
        char *copy = copy_name(buffer);
        free(cell->text);
        cell->text = copy;
    } else if (type == TYPE_INT) {
        char input[256];
        if (scanf("%255s", input) != 1 || strlen(input) == sizeof input - 1)
            report_error(node->line, "Não foi possível ler um inteiro para '%s'.", node->name);
        char *end;
        errno = 0;
        long long value = strtoll(input, &end, 10);
        if (end == input || *end != '\0')
            report_error(node->line, "'%s' é int; digite um inteiro em base decimal.", node->name);
        if (errno == ERANGE || value < -MAX_EXACT_INT || value > MAX_EXACT_INT)
            report_error(node->line, "Inteiro fora do intervalo permitido para '%s'.", node->name);
        cell->number = (double)value;
    } else {
        double number;
        if (scanf("%lf", &number) != 1 || !isfinite(number))
            report_error(node->line, "Não foi possível ler um número.");
        cell->number = number;
    }
}

void ast_run(Ast *node)
{
    if (!node)
        return;

    switch (node->kind) {
    case NODE_LIST:
        ast_run(node->left);
        ast_run(node->right);
        break;
    case NODE_DECL: {
        int count = node->size > 0 ? node->size : 1;
        free_cells(node);
        node->cells = allocate((size_t)count * sizeof *node->cells);
        if (node->type == TYPE_STRING) {
            for (int i = 0; i < count; i++)
                node->cells[i].text = copy_name("");
        }
        break;
    }
    case NODE_ASSIGN: {
        Value value = evaluate(node->left);
        Cell *cell = cell_of(node, node->right);
        if (node->binding->type == TYPE_STRING) {
            char *copy = copy_name(value.text);   /* copia antes de liberar (s = s) */
            free(cell->text);
            cell->text = copy;
        } else {
            cell->number = value.number;
        }
        break;
    }
    case NODE_READ:
        read_into(node);
        break;
    case NODE_PRINT:
    case NODE_PRINT_RAW:
        for (const Ast *arg = node->left; arg; arg = arg->right)
            print_value(evaluate(arg->left));
        if (node->kind == NODE_PRINT)
            putchar('\n');
        fflush(stdout);
        break;
    case NODE_IF:
    case NODE_IF_ELSE:
        if (evaluate(node->left).number != 0)
            ast_run(node->right);
        else
            ast_run(node->otherwise);
        break;
    case NODE_WHILE:
        while (evaluate(node->left).number != 0)
            ast_run(node->right);
        break;
    default:
        abort();
    }
}
