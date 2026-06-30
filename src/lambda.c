#include "thirdparty/termios.h"
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "lambda.h"

#define UNUSED(x) (void)(x)

Node *make_var(const char *name)
{
    Node *n = malloc(sizeof(Node));
    n->type = NODE_VAR;
    n->data.var.name = strdup(name);
    return n;
}

Node *make_abs(const char *param, Node *body)
{
    Node *n = malloc(sizeof(Node));
    n->type = NODE_ABS;
    n->data.abs.param = strdup(param);
    n->data.abs.body = body;
    return n;
}

Node *make_app(Node *func, Node *arg)
{
    Node *n = malloc(sizeof(Node));
    n->type = NODE_APP;
    n->data.app.func = func;
    n->data.app.arg = arg;
    return n;
}

Node *make_delta(const char *name)
{
    Node *n = malloc(sizeof(Node));
    n->type = NODE_DELTA;
    n->data.delta.name = strdup(name);
    return n;
}

void print_tree(Node *node)
{
    if (!node)
        return;
    switch (node->type)
    {
    case NODE_VAR:
        printf("%s", node->data.var.name);
        break;
    case NODE_DELTA:
        printf("[%s]", node->data.delta.name);
        break;
    case NODE_ABS:
        printf("(\\%s. ", node->data.abs.param);
        print_tree(node->data.abs.body);
        printf(")");
        break;
    case NODE_APP:
        printf("(");
        print_tree(node->data.app.func);
        printf(" ");
        print_tree(node->data.app.arg);
        printf(")");
        break;
    }
}
void print_tree_to_file(Node *node, FILE *f)
{
    if (!node)
        return;
    switch (node->type)
    {
    case NODE_VAR:
        fprintf(f, "%s", node->data.var.name);
        break;
    case NODE_DELTA:
        fprintf(f, "[%s]", node->data.delta.name);
        break;
    case NODE_ABS:
        fprintf(f, "(\\%s. ", node->data.abs.param);
        print_tree_to_file(node->data.abs.body, f);
        fprintf(f, ")");
        break;
    case NODE_APP:
        fprintf(f, "(");
        print_tree_to_file(node->data.app.func, f);
        fprintf(f, " ");
        print_tree_to_file(node->data.app.arg, f);
        fprintf(f, ")");
        break;
    }
}

void free_tree(Node *node)
{
    if (!node)
        return;
    switch (node->type)
    {
    case NODE_VAR:
        free(node->data.var.name);
        break;
    case NODE_DELTA:
        free(node->data.delta.name);
        break;
    case NODE_ABS:
        free(node->data.abs.param);
        free_tree(node->data.abs.body);
        break;
    case NODE_APP:
        free_tree(node->data.app.func);
        free_tree(node->data.app.arg);
        break;
    }
    free(node);
}

Node *clone_tree(Node *node)
{
    if (!node)
        return NULL;
    switch (node->type)
    {
    case NODE_VAR:
        return make_var(node->data.var.name);
    case NODE_DELTA:
        return make_delta(node->data.delta.name);
    case NODE_ABS:
        return make_abs(node->data.abs.param, clone_tree(node->data.abs.body));
    case NODE_APP:
        return make_app(clone_tree(node->data.app.func), clone_tree(node->data.app.arg));
    }
    return NULL;
}

void da_init(NodeArray *da)
{
    da->size = 0;
    da->capacity = 4;
    da->data = malloc(sizeof(Node *) * da->capacity);
}

void da_append(NodeArray *da, Node *node)
{
    if (da->size >= da->capacity)
    {
        da->capacity *= 2;
        da->data = realloc(da->data, sizeof(Node *) * da->capacity);
    }
    da->data[da->size++] = node;
}

void da_free(NodeArray *da)
{
    for (int i = 0; i < da->size; i++)
    {
        free_tree(da->data[i]);
    }
    free(da->data);
    da->data = NULL;
    da->size = 0;
    da->capacity = 0;
}

void env_init(Environment *env)
{
    env->size = 0;
    env->capacity = 4;
    env->entries = calloc(env->capacity, sizeof(EnvEntry)); // <-- ИСПРАВЛЕНО
}

void env_set(Environment *env, const char *name, Node *def)
{
    for (int i = 0; i < env->size; i++)
    {
        if (strcmp(env->entries[i].name, name) == 0)
        {
            free_tree(env->entries[i].definition);
            env->entries[i].definition = clone_tree(def);
            return;
        }
    }
    if (env->size >= env->capacity)
    {
        int old_cap = env->capacity;
        env->capacity *= 2;
        env->entries = realloc(env->entries, sizeof(EnvEntry) * env->capacity);
        // Wipe ONLY the newly added capacity slots from old_cap to the new end
        memset(&env->entries[old_cap], 0, sizeof(EnvEntry) * old_cap);
    }

    env->entries[env->size].name = strdup(name);
    env->entries[env->size].definition = clone_tree(def);
    env->size++;
}

Node *env_get(Environment *env, const char *name)
{
    for (int i = 0; i < env->size; i++)
    {
        if (strcmp(env->entries[i].name, name) == 0)
        {
            return env->entries[i].definition;
        }
    }
    return NULL;
}

void env_free(Environment *env)
{
    for (int i = 0; i < env->size; i++)
    {
        free(env->entries[i].name);
        free_tree(env->entries[i].definition);
    }
    free(env->entries);
    env->entries = NULL;
    env->size = 0;
    env->capacity = 0;
}

void tokenize(const char *source, TokenStream *stream)
{
    stream->size = 0;
    stream->capacity = 8;
    stream->cursor = 0;
    stream->tokens = malloc(sizeof(Token) * stream->capacity);
    int i = 0;
    while (source[i] != '\0')
    {
        if (isspace(source[i]))
        {
            i++;
            continue;
        }
        if (stream->size >= stream->capacity)
        {
            stream->capacity *= 2;
            stream->tokens = realloc(stream->tokens, sizeof(Token) * stream->capacity);
        }
        if (source[i] == '\\')
        {
            stream->tokens[stream->size].type = TOKEN_LAMBDA;
            stream->tokens[stream->size].value = strdup("\\");
            stream->size++;
            i++;
        }
        else if (source[i] == '.')
        {
            stream->tokens[stream->size].type = TOKEN_DOT;
            stream->tokens[stream->size].value = strdup(".");
            stream->size++;
            i++;
        }
        else if (source[i] == '(')
        {
            stream->tokens[stream->size].type = TOKEN_LPAREN;
            stream->tokens[stream->size].value = strdup("(");
            stream->size++;
            i++;
        }
        else if (source[i] == ')')
        {
            stream->tokens[stream->size].type = TOKEN_RPAREN;
            stream->tokens[stream->size].value = strdup(")");
            stream->size++;
            i++;
        }
        else if (isalnum(source[i]))
        {
            int start = i;
            while (isalnum(source[i]))
            {
                i++;
            }
            int len = i - start;
            char *ident = malloc(len + 1);
            strncpy(ident, &source[start], len);
            ident[len] = '\0';
            stream->tokens[stream->size].type = TOKEN_IDENT;
            stream->tokens[stream->size].value = ident;
            stream->size++;
        }
        else
        {
            i++;
        }
    }
    if (stream->size >= stream->capacity)
    {
        stream->capacity += 1;
        stream->tokens = realloc(stream->tokens, sizeof(Token) * stream->capacity);
    }
    stream->tokens[stream->size].type = TOKEN_EOF;
    stream->tokens[stream->size].value = strdup("EOF");
    stream->size++;
}

void free_token_stream(TokenStream *stream)
{
    for (int i = 0; i < stream->size; i++)
    {
        free(stream->tokens[i].value);
    }
    free(stream->tokens);
    stream->tokens = NULL;
    stream->size = 0;
    stream->capacity = 0;
    stream->cursor = 0;
}
static Node *make_church_body(int n)
{
    if (n <= 0)
    {
        return make_var("x");
    }
    return make_app(make_var("f"), make_church_body(n - 1));
}

Node *make_church_number(int n)
{
    return make_abs("f", make_abs("x", make_church_body(n)));
}
Node *parse_atom(TokenStream *stream, Environment *env)
{
    Token current = stream->tokens[stream->cursor];
    if (current.type == TOKEN_IDENT)
    {
        // Проверяем, является ли строка числом
        int is_numeric = 1;
        for (int i = 0; current.value[i] != '\0'; i++)
        {
            if (current.value[i] < '0' || current.value[i] > '9')
            {
                is_numeric = 0;
                break;
            }
        }

        // Если это число, инкрементируем курсор и возвращаем Church-число
        if (is_numeric && strlen(current.value) > 0)
        {
            stream->cursor++;
            int num = atoi(current.value);
            return make_church_number(num);
        }

        // Если это обычное слово/макрос — возвращаем старую логику
        stream->cursor++;
        if (env_get(env, current.value) != NULL)
        {
            return make_delta(current.value);
        }
        return make_var(current.value);
    }
    if (current.type == TOKEN_LAMBDA)
    {
        stream->cursor++;
        Token *params = malloc(sizeof(Token) * 16);
        int p_count = 0;
        while (stream->tokens[stream->cursor].type == TOKEN_IDENT)
        {
            params[p_count++] = stream->tokens[stream->cursor++];
        }
        if (stream->tokens[stream->cursor].type == TOKEN_DOT)
        {
            stream->cursor++;
        }
        Node *body = parse_expression(stream, env);
        for (int i = p_count - 1; i >= 0; i--)
        {
            body = make_abs(params[i].value, body);
        }
        free(params);
        return body;
    }
    if (current.type == TOKEN_LPAREN)
    {
        stream->cursor++;
        Node *expr = parse_expression(stream, env);
        // Заменяем старые строки 8-3 на строгую валидацию закрывающей скобки:
        if (stream->cursor < stream->size && stream->tokens[stream->cursor].type == TOKEN_RPAREN)
        {
            stream->cursor++;
            return expr;
        }
        else
        {
            free_tree(expr); // Выжигаем недостроенное дерево из памяти, предотвращая утечку
            return NULL;     // Сигнализируем системе о синтаксической ошибке!
        }

        return expr;
    }
    return NULL;
}

Node *parse_expression(TokenStream *stream, Environment *env)
{
    Node *expr = parse_atom(stream, env);
    if (!expr)
        return NULL;
    while (stream->cursor < stream->size)
    {
        TokenType next_type = stream->tokens[stream->cursor].type;
        if (next_type == TOKEN_RPAREN || next_type == TOKEN_EOF)
        {
            break;
        }
        Node *next_atom = parse_atom(stream, env);
        if (!next_atom)
            break;
        expr = make_app(expr, next_atom);
    }
    return expr;
}

void init_macros(Environment *env)
{
    env_init(env);
    TokenStream ts;

    tokenize("\\x.x", &ts);
    Node *id_node = parse_expression(&ts, env);
    env_set(env, "id", id_node);
    free_tree(id_node);
    free_token_stream(&ts);

    tokenize("\\x y z. x z (y z)", &ts);
    Node *cs_node = parse_expression(&ts, env);
    env_set(env, "cs", cs_node);
    free_tree(cs_node);
    free_token_stream(&ts);

    tokenize("\\f. (\\x. f (x x)) (\\x. f (x x))", &ts);
    Node *cy_node = parse_expression(&ts, env);
    env_set(env, "cy", cy_node);
    free_tree(cy_node);
    free_token_stream(&ts);

    tokenize("\\x y. x", &ts);
    Node *t_node = parse_expression(&ts, env);
    env_set(env, "true", t_node);
    free_tree(t_node);
    free_token_stream(&ts);

    tokenize("\\x y. y", &ts);
    Node *f_node = parse_expression(&ts, env);
    env_set(env, "false", f_node);
    free_tree(f_node);
    free_token_stream(&ts);

    tokenize("\\p q. p q false", &ts);
    Node *and_node = parse_expression(&ts, env);
    env_set(env, "and", and_node);
    free_tree(and_node);
    free_token_stream(&ts);

    tokenize("\\p q. p true q", &ts);
    Node *or_node = parse_expression(&ts, env);
    env_set(env, "or", or_node);
    free_tree(or_node);
    free_token_stream(&ts);

    tokenize("\\p. p false true", &ts);
    Node *not_node = parse_expression(&ts, env);
    env_set(env, "not", not_node);
    free_tree(not_node);
    free_token_stream(&ts);

    tokenize("\\n f x. f (n f x)", &ts);
    Node *succ_node = parse_expression(&ts, env);
    env_set(env, "succ", succ_node);
    free_tree(succ_node);
    free_token_stream(&ts);

    tokenize("\\m n f x. m f (n f x)", &ts);
    Node *plus_node = parse_expression(&ts, env);
    env_set(env, "plus", plus_node);
    free_tree(plus_node);
    free_token_stream(&ts);

    tokenize("\\m n f. m (n f)", &ts);
    Node *mult_node = parse_expression(&ts, env);
    env_set(env, "mult", mult_node);
    free_tree(mult_node);
    free_token_stream(&ts);

    tokenize("\\n f x. n (\\g h. h (g f)) (\\u. x) (\\u. u)", &ts);
    Node *pred_node = parse_expression(&ts, env);
    env_set(env, "pred", pred_node);
    free_tree(pred_node);
    free_token_stream(&ts);

    tokenize("\\m n. n pred m", &ts);
    Node *sub_node = parse_expression(&ts, env);
    env_set(env, "sub", sub_node);
    free_tree(sub_node);
    free_token_stream(&ts);

    tokenize("\\n. n (\\x. false) true", &ts);
    Node *iszero_node = parse_expression(&ts, env);
    env_set(env, "iszero", iszero_node);
    free_tree(iszero_node);
    free_token_stream(&ts);

    tokenize("\\m n. n (\\x. false) true", &ts);
    Node *div_node = parse_expression(&ts, env);
    env_set(env, "div", div_node);
    free_tree(div_node);
    free_token_stream(&ts);

    tokenize("\\b e. e b", &ts);
    Node *exp_node = parse_expression(&ts, env);
    env_set(env, "exp", exp_node);
    free_tree(exp_node);
    free_token_stream(&ts);

    tokenize("\\m n. iszero (sub m n)", &ts);
    Node *loq_node = parse_expression(&ts, env);
    env_set(env, "loq", loq_node);
    free_tree(loq_node);
    free_token_stream(&ts);

    tokenize("\\m n.and (loq m n) (loq n m)", &ts);
    Node *eq_node = parse_expression(&ts, env);
    env_set(env, "eq", eq_node);
    free_tree(eq_node);
    free_token_stream(&ts);

    tokenize("\\x y f. f x y", &ts);
    Node *pair_node = parse_expression(&ts, env);
    env_set(env, "pair", pair_node);
    free_tree(pair_node);
    free_token_stream(&ts);

    tokenize("\\p. p (\\x y. x)", &ts);
    Node *fst_node = parse_expression(&ts, env);
    env_set(env, "fst", fst_node);
    free_tree(fst_node);
    free_token_stream(&ts);

    tokenize("\\p. p (\\x y. y)", &ts);
    Node *snd_node = parse_expression(&ts, env);
    env_set(env, "snd", snd_node);
    free_tree(snd_node);
    free_token_stream(&ts);

    tokenize("\\x y. pair false (pair x y)", &ts);
    Node *cons_node = parse_expression(&ts, env);
    env_set(env, "cons", cons_node);
    free_tree(cons_node);
    free_token_stream(&ts);

    tokenize("pair true true", &ts);
    Node *nil_node = parse_expression(&ts, env);
    env_set(env, "nil", nil_node);
    free_tree(nil_node);
    free_token_stream(&ts);

    tokenize("\\l. fst (snd l)", &ts);
    Node *head_node = parse_expression(&ts, env);
    env_set(env, "head", head_node);
    free_tree(head_node);
    free_token_stream(&ts);

    tokenize("\\l. snd (snd l)", &ts);
    Node *tail_node = parse_expression(&ts, env);
    env_set(env, "tail", tail_node);
    free_tree(tail_node);
    free_token_stream(&ts);
}

int get_tree_depth(Node *node)
{
    if (!node)
        return 0;
    int left_depth = 0;
    int right_depth = 0;
    switch (node->type)
    {
    case NODE_VAR:
    case NODE_DELTA:
        return 1;
    case NODE_ABS:
        return 1 + get_tree_depth(node->data.abs.body);
    case NODE_APP:
        left_depth = get_tree_depth(node->data.app.func);
        right_depth = get_tree_depth(node->data.app.arg);
        return 1 + (left_depth > right_depth ? left_depth : right_depth);
    }
    return 0;
}

const char *env_reverse_lookup(Environment *env, Node *node)
{
    if (!node)
        return NULL;
    for (int i = 0; i < env->size; i++)
    {
        if (trees_equal(node, env->entries[i].definition))
        {
            return env->entries[i].name;
        }
    }
    return NULL;
}
static int is_free_var(Node *node, const char *name)
{
    if (!node)
        return 0;
    if (node->type == NODE_VAR)
        return strcmp(node->data.var.name, name) == 0;
    if (node->type == NODE_DELTA)
        return strcmp(node->data.delta.name, name) == 0;
    if (node->type == NODE_ABS)
    {
        if (strcmp(node->data.abs.param, name) == 0)
            return 0;
        return is_free_var(node->data.abs.body, name);
    }
    if (node->type == NODE_APP)
    {
        return is_free_var(node->data.app.func, name) || is_free_var(node->data.app.arg, name);
    }
    return 0;
}

static char *ask_alpha_rename(const char *old_name)
{
    const char *env_val = getenv("INTERACTIVE_ALPHA");
    if (!env_val || strcmp(env_val, "1") != 0)
    {
        static int fresh_counter = 0;
        char *def_name = malloc(32);
        snprintf(def_name, 32, "%s%d", old_name, fresh_counter++);
        return def_name;
    }

    char *new_name = malloc(128);
    char prompt[256];
    snprintf(prompt, sizeof(prompt), "  ⚠️ Alpha conflict! Rename bound variable '%s' to: ", old_name);

    while (1)
    {
        get_line_with_history(new_name, 128, NULL, prompt);
        new_name[strcspn(new_name, "\n\r ")] = '\0';

        if (strlen(new_name) > 0 && strcmp(new_name, old_name) != 0)
        {
            break;
        }
        printf("  [!] Please enter a unique, non-empty name.\n");
    }
    return new_name;
}

static void rename_variable(Node *node, const char *old_name, const char *new_name)
{
    if (!node)
        return;
    if (node->type == NODE_VAR)
    {
        if (strcmp(node->data.var.name, old_name) == 0)
        {
            free(node->data.var.name);
            node->data.var.name = strdup(new_name);
        }
    }
    else if (node->type == NODE_DELTA)
    {
        if (strcmp(node->data.delta.name, old_name) == 0)
        {
            free(node->data.delta.name);
            node->data.delta.name = strdup(new_name);
        }
    }
    else if (node->type == NODE_ABS)
    {
        if (strcmp(node->data.abs.param, old_name) == 0)
        {
            free(node->data.abs.param);
            node->data.abs.param = strdup(new_name);
        }
        rename_variable(node->data.abs.body, old_name, new_name);
    }
    else if (node->type == NODE_APP)
    {
        rename_variable(node->data.app.func, old_name, new_name);
        rename_variable(node->data.app.arg, old_name, new_name);
    }
}

Node *substitute(Node *node, const char *var_name, Node *replacement)
{
    if (!node)
        return NULL;
    switch (node->type)
    {
    case NODE_VAR:
        if (strcmp(node->data.var.name, var_name) == 0)
        {
            Node *res = clone_tree(replacement);
            free_tree(node);
            return res;
        }
        return node;

    case NODE_ABS:
        if (strcmp(node->data.abs.param, var_name) == 0)
        {
            return node;
        }
        if (is_free_var(replacement, node->data.abs.param))
        {
            char *new_name = ask_alpha_rename(node->data.abs.param);
            rename_variable(node, node->data.abs.param, new_name);
            free(new_name);
        }

        node->data.abs.body = substitute(node->data.abs.body, var_name, replacement);
        return node;
    case NODE_APP:
        node->data.app.func = substitute(node->data.app.func, var_name, replacement);
        node->data.app.arg = substitute(node->data.app.arg, var_name, replacement);
        return node;
    case NODE_DELTA:
        return node;
    }
    return node;
}
Node *delta_reduce(Node *node, Environment *env, int *changed)
{
    if (!node)
        return NULL;
    if (node->type == NODE_DELTA)
    {
        Node *def = env_get(env, node->data.delta.name);
        if (def)
        {
            Node *expanded = clone_tree(def);
            free_tree(node);
            *changed = 1;
            return expanded;
        }
    }
    if (node->type == NODE_APP)
    {
        node->data.app.func = delta_reduce(node->data.app.func, env, changed);
        node->data.app.arg = delta_reduce(node->data.app.arg, env, changed);
    }
    else if (node->type == NODE_ABS)
    {
        node->data.abs.body = delta_reduce(node->data.abs.body, env, changed);
    }
    return node;
}
Node *beta_reduce(Node *node, int *changed)
{
    if (!node)
        return NULL;
    if (node->type == NODE_APP && node->data.app.func->type == NODE_ABS)
    {
        Node *abs = node->data.app.func;
        Node *arg = node->data.app.arg;
        Node *body_clone = clone_tree(abs->data.abs.body);
        Node *reduced = substitute(body_clone, abs->data.abs.param, arg);
        free_tree(node);
        *changed = 1;
        return reduced;
    }
    if (node->type == NODE_APP)
    {
        node->data.app.func = beta_reduce(node->data.app.func, changed);
        if (*changed)
            return node;
        node->data.app.arg = beta_reduce(node->data.app.arg, changed);
        return node;
    }
    if (node->type == NODE_ABS)
    {
        node->data.abs.body = beta_reduce(node->data.abs.body, changed);
        return node;
    }
    return node;
}
Node *eta_reduce(Node *node, int *changed)
{
    if (!node)
        return NULL;
    if (node->type == NODE_ABS)
    {
        Node *body = node->data.abs.body;
        if (body->type == NODE_APP && body->data.app.arg->type == NODE_VAR)
        {
            if (strcmp(body->data.app.arg->data.var.name, node->data.abs.param) == 0)
            {
                if (is_free_var(node->data.abs.body->data.app.arg, node->data.abs.param))
                {
                    Node *func_clone = clone_tree(body->data.app.func);
                    free_tree(node);
                    *changed = 1;
                    return func_clone;
                }
            }
        }
    }
    if (node->type == NODE_ABS)
    {
        node->data.abs.body = eta_reduce(node->data.abs.body, changed);
    }
    else if (node->type == NODE_APP)
    {
        node->data.app.func = eta_reduce(node->data.app.func, changed);
        node->data.app.arg = eta_reduce(node->data.app.arg, changed);
    }
    return node;
}
Node *evaluate(Node *node, Environment *env)
{
    int changed;
    do
    {
        changed = 0;
        node = delta_reduce(node, env, &changed);
        if (!changed)
        {
            node = beta_reduce(node, &changed);
        }
        if (!changed)
        {
            node = eta_reduce(node, &changed);
        }
    } while (changed);
    return node;
}
int trees_equal(Node *a, Node *b)
{
    if (!a && !b)
        return 1;
    if (!a || !b)
        return 0;
    if (a->type != b->type)
        return 0;
    switch (a->type)
    {
    case NODE_VAR:
        return strcmp(a->data.var.name, b->data.var.name) == 0;
    case NODE_DELTA:
        return strcmp(a->data.delta.name, b->data.delta.name) == 0;
    case NODE_ABS:
        if (strcmp(a->data.abs.param, b->data.abs.param) != 0)
            return 0;
        return trees_equal(a->data.abs.body, b->data.abs.body);
    case NODE_APP:
        return trees_equal(a->data.app.func, b->data.app.func) &&
               trees_equal(a->data.app.arg, b->data.app.arg);
    }
    return 0;
}
int count_church_applications(Node *node, const char *f_param, const char *x_param)
{
    if (!node)
        return -1;
    if (node->type == NODE_VAR)
    {
        if (strcmp(node->data.var.name, x_param) == 0)
            return 0;
        return -1;
    }
    if (node->type == NODE_APP)
    {
        Node *func = node->data.app.func;
        Node *arg = node->data.app.arg;
        if (func->type == NODE_VAR && strcmp(func->data.var.name, f_param) == 0)
        {
            int inner_count = count_church_applications(arg, f_param, x_param);
            if (inner_count != -1)
                return inner_count + 1;
        }
    }
    return -1;
}
void report_parse_error(const char *formula, TokenStream *stream, const char *error_msg)
{
    if (!formula || !stream)
        return;

    printf("  \033[1;31m[Syntax Error]\033[0m %s\n", error_msg);
    printf("    %s\n", formula);

    // Вычисляем, сколько пробелов нужно напечатать до стрелочки
    printf("    ");
    int cursor_idx = stream->cursor;
    if (cursor_idx > stream->size)
        cursor_idx = stream->size;
    if (cursor_idx < 0)
        cursor_idx = 0;

    // Ищем токен в исходной строке, чтобы узнать его точную физическую позицию
    int spaces = 0;
    if (cursor_idx < stream->size && strlen(stream->tokens[cursor_idx].value) > 0)
    {
        char *match = strstr(formula, stream->tokens[cursor_idx].value);
        if (match)
        {
            spaces = (int)(match - formula);
        }
    }
    else if (stream->size > 0)
    {
        // Если это конец строки (EOF), ставим стрелочку в самый конец формулы
        spaces = strlen(formula);
    }

    for (int i = 0; i < spaces; i++)
    {
        printf(" ");
    }
    printf("\033[1;32m^\033[0m\n\n");
}
void env_delete(Environment *env, const char *name)
{
    int found_idx = -1;
    for (int i = 0; i < env->size; i++)
    {
        if (strcmp(env->entries[i].name, name) == 0)
        {
            found_idx = i;
            break;
        }
    }
    if (found_idx == -1)
    {
        printf("  Macro %s not found.\n", name);
        return;
    }
    free(env->entries[found_idx].name);
    free_tree(env->entries[found_idx].definition);
    for (int i = found_idx; i < env->size - 1; i++)
    {
        env->entries[i] = env->entries[i + 1];
    }
    env->size--;
    printf("  Macro %s successfully deleted.\n", name);
}
void history_init(History *h)
{
    h->size = 0;
    h->capacity = 16;
    h->index = 0;
    h->lines = malloc(sizeof(char *) * h->capacity);
    memset(h->lines, 0, sizeof(char *) * h->capacity); // <-- FORCE ZERO BASE
    h->draft = strdup("");
}

void history_add(History *h, const char *line)
{
    if (strlen(line) == 0)
        return;
    if (h->size > 0 && strcmp(h->lines[h->size - 1], line) == 0)
        return;
    if (h->size >= h->capacity)
    {
        int old_cap = h->capacity;
        h->capacity *= 2;
        h->lines = realloc(h->lines, sizeof(char *) * h->capacity);
        memset(&h->lines[old_cap], 0, sizeof(char *) * old_cap); // <-- ZERO FRESH MEMORY
    }
    h->lines[h->size++] = strdup(line);
}

void history_free(History *h)
{
    for (int i = 0; i < h->size; i++)
        free(h->lines[i]);
    free(h->lines);
    free(h->draft);
}
static void redraw_zipper(const char *prompt, const char *left, int left_len, const char *right, int right_len)
{
    UNUSED(left_len);
    printf("\r%s%s", prompt, left);
    for (int i = right_len - 1; i >= 0; i--)
    {
        putchar(right[i]);
    }
    printf("\033[K");
    if (right_len > 0)
    {
        printf("\033[%dD", right_len);
    }
    fflush(stdout);
}
int get_line_with_history(char *buffer, int max_len, History *h, const char *prompt)
{
    struct termios old_t, new_t;
    tcgetattr(STDIN_FILENO, &old_t);
    new_t = old_t;
    new_t.c_lflag &= ~(ICANON | ECHO);
    tcsetattr(STDIN_FILENO, TCSANOW, &new_t);

    printf("%s", prompt);
    fflush(stdout);

    if (h)
    {
        h->index = h->size;
        free(h->draft);
        h->draft = strdup("");
    }

    char *left = calloc(max_len, 1);
    char *right = calloc(max_len, 1);
    int left_len = 0;
    int right_len = 0;

    memset(buffer, 0, max_len);

    while ((left_len + right_len) < max_len - 1)
    {
        int c;
#ifdef _WIN32
        c = _getch();
        if (c == '\r')
            c = '\n';
#else
        char ch;
        if (read(STDIN_FILENO, &ch, 1) <= 0)
            break;
        c = (unsigned char)ch;
#endif

        if (c == '\n')
        {
            printf("\n");
            break;
        }
        else if (c == 127 || c == 8)
        {
            if (left_len > 0)
            {
                left_len--;
                left[left_len] = '\0';
                redraw_zipper(prompt, left, left_len, right, right_len);
            }
        }
        else if (c == 1)
        { // Ctrl+A (Home)
            while (left_len > 0)
            {
                left_len--;
                right[right_len++] = left[left_len];
                left[left_len] = '\0';
            }
            right[right_len] = '\0';
            printf("\r%s", prompt);
            fflush(stdout);
        }
        else if (c == 5)
        { // Ctrl+E (End)
            while (right_len > 0)
            {
                right_len--;
                left[left_len++] = right[right_len];
                right[right_len] = '\0';
            }
            left[left_len] = '\0';
            printf("\r%s%s", prompt, left);
            fflush(stdout);
        }
        else if (c == 11)
        { // Ctrl+K (Kill right)
            memset(right, 0, max_len);
            right_len = 0;
            redraw_zipper(prompt, left, left_len, right, right_len);
        }
        else if (c == 21)
        { // Ctrl+U (Kill left)
            memset(left, 0, max_len);
            left_len = 0;
            redraw_zipper(prompt, left, left_len, right, right_len);
        }
        else if (c == 12)
        {                  // Ctrl+L (Чистая ANSI-очистка экрана)
            printf("\ec"); // Твой идеальный вариант аппаратного сброса терминала
            redraw_zipper(prompt, left, left_len, right, right_len);
        }
        else if (c == 0 || c == 224 || c == '\e')
        {
            int is_up = 0, is_down = 0, is_left = 0, is_right = 0;

#ifdef _WIN32
            if (c == 0 || c == 224)
            {
                int arrow = _getch();
                if (arrow == 72)
                    is_up = 1;
                if (arrow == 80)
                    is_down = 1;
                if (arrow == 75)
                    is_left = 1;
                if (arrow == 77)
                    is_right = 1;
            }
            else if (c == '\e')
            {
                // Обработка ANSI-стрелок от Git Bash / MSYS2 внутри Windows
                if (_kbhit() && _getch() == '[')
                {
                    int arrow = _getch();
                    if (arrow == 'A')
                        is_up = 1;
                    if (arrow == 'B')
                        is_down = 1;
                    if (arrow == 'D')
                        is_left = 1;
                    if (arrow == 'C')
                        is_right = 1;
                }
            }
#else
            char seq;
            if (read(STDIN_FILENO, &seq, 1) > 0 && read(STDIN_FILENO, &seq, 1) > 0)
            {
                if (seq == '[')
                {
                    if (seq == 'A')
                        is_up = 1;
                    if (seq == 'B')
                        is_down = 1;
                    if (seq == 'D')
                        is_left = 1;
                    if (seq == 'C')
                        is_right = 1;
                }
            }
#endif

            if (is_up)
            {
                if (h->index > 0)
                {
                    if (h->index == h->size)
                    {
                        free(h->draft);
                        int b_idx = 0;
                        for (int i = 0; i < left_len; i++)
                            buffer[b_idx++] = left[i];
                        for (int i = right_len - 1; i >= 0; i--)
                            buffer[b_idx++] = right[i];
                        buffer[b_idx] = '\0';
                        h->draft = strdup(buffer);
                    }
                    h->index--;
                    memset(left, 0, max_len);
                    memset(right, 0, max_len);
                    strcpy(left, h->lines[h->index]);
                    left_len = strlen(left);
                    right_len = 0;
                    redraw_zipper(prompt, left, left_len, right, right_len);
                }
            }
            else if (is_down)
            {
                if (h->index < h->size)
                {
                    h->index++;
                    memset(left, 0, max_len);
                    memset(right, 0, max_len);
                    if (h->index == h->size)
                    {
                        strcpy(left, h->draft);
                    }
                    else
                    {
                        strcpy(left, h->lines[h->index]);
                    }
                    left_len = strlen(left);
                    right_len = 0;
                    redraw_zipper(prompt, left, left_len, right, right_len);
                }
            }
            else if (is_left)
            {
                if (left_len > 0)
                {
                    left_len--;
                    right[right_len] = left[left_len];
                    left[left_len] = '\0';
                    right_len++;
                    right[right_len] = '\0';
                    printf("\033[D");
                    fflush(stdout);
                }
            }
            else if (is_right)
            {
                if (right_len > 0)
                {
                    right_len--;
                    left[left_len] = right[right_len];
                    right[right_len] = '\0';
                    left_len++;
                    left[left_len] = '\0';
                    printf("\033[C");
                    fflush(stdout);
                }
            }
        }
        else if (c >= 32 && c <= 126)
        {
            left[left_len] = (char)c;
            left_len++;
            left[left_len] = '\0';
            redraw_zipper(prompt, left, left_len, right, right_len);
        }
    }

    int b_idx = 0;
    for (int i = 0; i < left_len; i++)
        buffer[b_idx++] = left[i];
    for (int i = right_len - 1; i >= 0; i--)
        buffer[b_idx++] = right[i];
    buffer[b_idx] = '\0';

    free(left);
    free(right);
    tcsetattr(STDIN_FILENO, TCSANOW, &old_t);
    return b_idx;
}
void env_save_to_file(Environment *env, const char *filepath)
{
    FILE *f = fopen(filepath, "w");
    if (!f)
    {
        printf("  [!] Error: Could not write to file %s\n", filepath);
        return;
    }
    for (int i = 0; i < env->size; i++)
    {
        fprintf(f, "%s=", env->entries[i].name);
        print_tree_to_file(env->entries[i].definition, f);
        fprintf(f, "\n");
    }
    fclose(f);
    printf("  [+] Environment saved cleanly to %s\n", filepath);
}

void env_load_from_file(Environment *env, const char *filepath)
{
    FILE *f = fopen(filepath, "r");
    if (!f)
        return;
    char line[256];
    while (fgets(line, sizeof(line), f))
    {
        line[strcspn(line, "\n")] = '\0';
        char *eq = strchr(line, '=');
        if (eq)
        {
            *eq = '\0';
            char *name = line;
            char *expr = eq + 1;
            if (strlen(name) > 0 && strlen(expr) > 0)
            {
                TokenStream ts;
                tokenize(expr, &ts);
                Node *nt = parse_expression(&ts, env);
                if (nt)
                {
                    env_set(env, name, nt);
                    free_tree(nt);
                }
                free_token_stream(&ts);
            }
        }
    }
    fclose(f);
    printf("  [+] Successfully imported saved macros from %s\n", filepath);
}
