#ifndef LAMBDA_H
#define LAMBDA_H

typedef enum
{
    NODE_VAR,
    NODE_ABS,
    NODE_APP,
    NODE_DELTA
} NodeType;

struct Node;

typedef struct
{
    char *name;
} VarData;

typedef struct
{
    char *param;
    struct Node *body;
} AbsData;

typedef struct
{
    struct Node *func;
    struct Node *arg;
} AppData;

typedef struct
{
    char *name;
} DeltaData;

typedef struct Node
{
    NodeType type;
    union
    {
        VarData var;
        AbsData abs;
        AppData app;
        DeltaData delta;
    } data;
} Node;

typedef struct
{
    Node **data;
    int size;
    int capacity;
} NodeArray;

typedef struct
{
    char *name;
    Node *definition;
} EnvEntry;

typedef struct
{
    char **lines;
    int size;
    int capacity;
    int index;
    char *draft;
} History;

typedef struct
{
    EnvEntry *entries;
    int size;
    int capacity;
} Environment;

typedef enum
{
    TOKEN_LAMBDA,
    TOKEN_DOT,
    TOKEN_LPAREN,
    TOKEN_RPAREN,
    TOKEN_IDENT,
    TOKEN_EOF
} TokenType;

typedef struct
{
    TokenType type;
    char *value;
} Token;

typedef struct
{
    Token *tokens;
    int size;
    int capacity;
    int cursor;
} TokenStream;

Node *make_var(const char *name);
Node *make_abs(const char *param, Node *body);
Node *make_app(Node *func, Node *arg);
Node *make_delta(const char *name);

void free_tree(Node *node);
void print_tree(Node *node);
void print_tree_to_file(Node *node, FILE *f);
int get_tree_depth(Node *node);
Node *clone_tree(Node *node);

void da_init(NodeArray *da);
void da_append(NodeArray *da, Node *node);
void da_free(NodeArray *da);

void env_init(Environment *env);
void env_set(Environment *env, const char *name, Node *def);
Node *env_get(Environment *env, const char *name);
void env_free(Environment *env);
void env_delete(Environment *env, const char *name);
void env_save_to_file(Environment *env, const char *filepath);
void env_load_from_file(Environment *env, const char *filepath);
const char *env_reverse_lookup(Environment *env, Node *node);

void tokenize(const char *source, TokenStream *stream);
void free_token_stream(TokenStream *stream);
Node *parse_atom(TokenStream *stream, Environment *env);
Node *parse_expression(TokenStream *stream, Environment *env);

Node *substitute(Node *node, const char *var_name, Node *replacement);
Node *delta_reduce(Node *node, Environment *env, int *changed);
Node *beta_reduce(Node *node, int *changed);
Node *eta_reduce(Node *node, int *changed);
Node *evaluate(Node *node, Environment *env);

void history_init(History *h);
void history_add(History *h, const char *line);
void history_free(History *h);
int get_line_with_history(char *buffer, int max_len, History *h, const char *prompt);

int trees_equal(Node *a, Node *b);
void init_macros(Environment *env);
int count_church_applications(Node *node, const char *f_param, const char *x_param);
void report_parse_error(const char *formula, TokenStream *stream, const char *error_msg);

#endif
