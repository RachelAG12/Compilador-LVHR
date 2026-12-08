# LVH+R — documentação da linguagem

Projeto final de Compiladores — IFCE campus Aracati — Prof. Diego Rocha

**Nome:** LVH+R  **Extensão dos programas:** `.lvhr`
**Implementação:** Flex (`lexico.l`) + Bison (`sintatico.y`) + AST em C (`ast.c`, `ast.h`).
O programa é lido, vira uma **AST**, passa por **análise semântica** (variáveis e tipos) e é **executado** percorrendo a árvore.

## Como compilar e executar
```
sudo apt install flex bison gcc make     # Linux / WSL
make                                     # gera o executável ./lvhr
./lvhr exemplos/fatorial.lvhr            # executa um programa
./lvhr exemplos/fatorial.lvhr --ast      # mostra a AST em vez de executar
```

## Visão geral
- Os comandos **não precisam de `;`** (ele é aceito, mas opcional). Um comando por linha é o estilo recomendado.
- Palavras-chave **não diferenciam maiúsculas de minúsculas** (`SE` = `se`). Nomes de variáveis diferenciam.
- Blocos usam chaves `{ }`, obrigatórias em `SE`, `SENAO` e `repete`.

## Comentários
```
// comentário de uma linha
/* comentário
   de várias linhas */
```

## Tipos e declaração de variáveis
| Declaração      | Tipo                 |
|-----------------|----------------------|
| `int n`         | inteiro              |
| `float x`       | real (também `var x`)|
| `string s`      | texto                |
| `int v[10]`     | vetor (índices 0 a 9)|

- Toda variável precisa ser declarada antes de usar. Começam em `0` / `0.0` / `""`.
- Inteiros são exatos até 9.007.199.254.740.991 (por isso o fatorial vai até 18!).
- `int` recebe `int`; `float` aceita `int` ou `float`; `string` só aceita `string`.
- Vetores de qualquer tipo: `string nomes[5]`, `float notas[3]`. Acesso fora do tamanho gera erro em execução.

## Operadores
| Tipo       | Operadores                                                       |
|------------|------------------------------------------------------------------|
| Aritmético | `+  -  *  /  %` (`/` entre `int` é divisão inteira; `%` só com `int`) |
| Comparação | `==  !=  <  >  <=  >=` (também comparam `string` com `string`)    |
| Lógico     | `e` (ou `&&`), `ou` (ou `\|\|`), `nao` (ou `!`)                   |
| Ternário   | `condição ? valor1 : valor2`                                     |

Precedência, da menor para a maior: `?:`, `ou`, `e`, `nao`, comparações, `+ -`, `* / %`, `-` unário.
Verdadeiro é qualquer valor diferente de 0; operações lógicas e comparações resultam em 1 ou 0.

## Entrada e saída
```
leia(x)            // lê int, float ou string para x
leia(v[i])         // lê direto para um elemento de vetor
escreva(a, " ", b) // escreve vários itens e PULA a linha no final
imprima("Nome: ")  // igual ao escreva, mas SEM pular a linha (bom para pedir dados)
```
Para `int`, digite um inteiro decimal, como `42` ou `-3`. Para `float`, use ponto decimal, como `7.5`. Ao ler uma `string`, `leia` ignora espaços em branco iniciais e captura até 255 bytes do texto da linha. Nomes com espaços, como `Raquel Gondim`, são aceitos dentro desse limite.

A saída mostra `int` sem casas decimais e `float` com duas casas.
Sequências aceitas em strings: `\n`, `\t`, `\"`, `\\`.

## Condicional e repetição
```
SE (condicao) { ... }
SE (condicao) { ... } SENAO { ... }
repete (condicao) { ... }      // enquanto a condição for verdadeira
```

## Gramática (resumo)
```
programa   -> comando*
comando    -> tipo ID                      | tipo ID '[' INTEIRO ']'
            | ID '=' expr                  | ID '[' expr ']' '=' expr
            | 'leia' '(' ID ['[' expr ']'] ')'
            | 'escreva' '(' args ')'       | 'imprima' '(' args ')'
            | 'SE' '(' expr ')' bloco ['SENAO' bloco]
            | 'repete' '(' expr ')' bloco
bloco      -> '{' comando* '}'
args       -> expr (',' expr)*
expr       -> INTEIRO | REAL | TEXTO | ID | ID '[' expr ']' | '(' expr ')'
            | '-' expr | 'nao' expr | expr OP expr | expr '?' expr ':' expr
```

## Fases do compilador
1. **Léxico** (`lexico.l`): texto → tokens (ignora comentários e espaços).
2. **Sintático** (`sintatico.y`): tokens → **AST**.
3. **Semântico** (`ast_check` em `ast.c`): tabela de símbolos por bloco, tipos das expressões.
4. **Execução** (`ast_run` em `ast.c`): percorre a AST executando cada nó.

## Erros detectados (sempre com o número da linha)
variável não declarada ou repetida no mesmo bloco · string misturada com número · real atribuído a `int` ·
`%` com real · vetor usado sem índice ou índice em variável simples · índice não inteiro ou fora do vetor ·
condição do tipo string · divisão por zero · resultado fora do intervalo · caractere inválido ·
string ou comentário `/* */` não fechado · erro de sintaxe.

## Requisitos do projeto × onde estão
| Requisito                          | Como está na LVH+R                              |
|------------------------------------|-------------------------------------------------|
| Nome e extensão                    | LVH+R, `.lvhr` (verificada ao executar)          |
| Comentários                        | `//` e `/* */`                                  |
| Variáveis int, float e string      | `int`, `float`, `string`                        |
| Operações aritméticas              | `+ - * / %`                                     |
| Leitura                            | `leia(x)`                                       |
| Escrita de texto e variáveis       | `escreva(...)` e `imprima(...)`                 |
| Operações lógicas                  | `e`, `ou`, `nao`                                |
| Estrutura condicional              | `SE` / `SENAO`                                  |
| Estrutura de repetição             | `repete`                                        |
| Arrays (vetores)                   | `int v[10]`, `v[i]`                             |
| Opcional: operador ternário        | `c ? a : b`                                     |

## Exemplos (pasta `exemplos/`)

| Programa | Como executar | Entrada de exemplo | Resultado esperado |
|----------|---------------|--------------------|--------------------|
| Fatorial | `./lvhr exemplos/fatorial.lvhr` | `Raquel` e `5`, em linhas separadas | `Ola, Raquel! 5! = 120` |
| Média ponderada | `./lvhr exemplos/media_ifce.lvhr` | `8` e `6` | `Media ponderada: 6.80` e `Situacao: AVALIACAO FINAL` |

O fatorial multiplica os fatores de 2 até o número informado. O resultado começa em 1, então o programa também calcula corretamente `0!` e `1!`. São aceitos valores de 0 a 18.

A média ponderada guarda duas notas e seus pesos (2 e 3) em vetores, percorre os elementos com `repete` e divide a soma ponderada pela soma dos pesos. A classificação usa a regra simplificada do exemplo: aprovação a partir de 7, avaliação final de 3 até abaixo de 7 e reprovação abaixo de 3.

Use `./lvhr exemplos/media_ifce.lvhr --ast` para visualizar a árvore da média ponderada. Nesse modo, o programa é analisado sem ler as notas nem executar os comandos da árvore.
