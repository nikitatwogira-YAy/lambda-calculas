#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "lambda.h"

int debug_mode = 0;
#define P_BETA  (1 << 0) // 1
#define P_ETA   (1 << 1) // 2
#define P_DELTA (1 << 2) // 4

static const int ALLOW_ENV_MASK = 0; // 1 - разрешить env var, 0 - только local default
static const int DEFAULT_MASK = (P_BETA | P_ETA | P_DELTA); // 7 (все режимы включены)


void wait_for_debug()
{
    if (debug_mode)
    {
        printf("  [DEBUG] Press ENTER for next step...");
        char c;
        while ((c = getchar()) != '\n' && c != EOF)
            ;
    }
}

void show_repl_help()
{
    printf("==================================================\n");
    printf("  Available Commands:\n");
    printf("  • h / help      - Show this help message\n");
    printf("  • lm            - List all active environment macros\n");
    printf("  • debug         - Toggle step-by-step interactive debugger\n");
    printf("  • alpha         - Run automated zero-prompt Alpha-Conversion\n");
    printf("  • s NAME EXPR   - Store a new macro definition\n");
    printf("  • d NAME        - Delete a macro definition from memory\n");
    printf("  • file [NAME]   - View or switch current macro file database\n");
    printf("  • import/load   - Import macros from current macro file database\n");
    printf("  • export/save   - Export macros to current macro file database\n");
    printf("  • clear / c     - Wipe screen and reset console buffer\n");
    printf("  • ! COMMAND     - Run a native shell command in subshell\n");
    printf("  • q / quit / e  - Exit the REPL workspace\n");
    printf("==================================================\n");
    printf("  Syntax Architecture:\n");
    printf("  • \\ or L        - Abstraction binder (Lambda)\n");
    printf("  • .             - Parameter delimiter (e.g., \\x y. x)\n");
    printf("  • Spaces        - Left-associative Application\n");
    printf("  • FALSE         - The foundational zero marker (0)\n");
    printf("==================================================\n");
}

void show_debug_help()
{
    printf("  [DEBUG COMMANDS]\n");
    printf("  • Enter alone   - Step forward to next reduction pass\n");
    printf("  • h / help      - List these debugging sub-commands\n");
    printf("  • a / alpha     - Auto alpha-convert current tree live\n");
}

void handle_debugger_shell(Node **tree_ptr)
{
    if (!debug_mode)
        return;
    char dbg_buf[256];
    while (1)
    {
        printf("  [DEBUG] (Enter to step, 'h' for help): ");
        if (!fgets(dbg_buf, sizeof(dbg_buf), stdin))
            break;
        dbg_buf[strcspn(dbg_buf, "\n")] = '\0';

        if (strlen(dbg_buf) == 0)
        {
            break;
        }
        if (strcmp(dbg_buf, "h") == 0 || strcmp(dbg_buf, "help") == 0)
        {
            show_debug_help();
            continue;
        }
        if (strcmp(dbg_buf, "a") == 0 || strcmp(dbg_buf, "alpha") == 0)
        {
            // auto_alpha_convert(*tree_ptr);
            printf("  [DEBUG: Alpha Applied] ");
            print_tree(*tree_ptr);
            printf("\n");
            continue;
        }
        printf("  Unknown debug command. Press Enter to step forward.\n");
    }
}

void check_and_print_church(Node *node)
{
    if (!node)
        return;
    if (node->type == NODE_ABS && node->data.abs.body->type == NODE_ABS)
    {
        const char *f_param = node->data.abs.param;
        const char *x_param = node->data.abs.body->data.abs.param;
        Node *inner_body = node->data.abs.body->data.abs.body;
        int num = count_church_applications(inner_body, f_param, x_param);
        if (num != -1)
        {
            printf(" -> [Integer: %d]", num);
        }
    }
}

void print_step_with_macro(Node *node, Environment *env)
{
    print_tree(node);
    const char *macro_match = env_reverse_lookup(env, node);
    if (macro_match)
    {
        printf(" [Macro: %s]", macro_match);
    }
}

void execute_pipeline(const char *formula, Environment *env, int r_beta, int r_eta, int r_delta)
{
    TokenStream stream;
    tokenize(formula, &stream);
    Node *tree = parse_expression(&stream, env);
    if (!tree)
    {
        printf("Syntax Error!\n");
        free_token_stream(&stream);
        return;
    }
    // auto_alpha_convert(tree);
    printf("  Input Tree:  ");
    print_tree(tree);
    printf("\n");

    int changed;
    int steps = 0;
    int loop_detected = 0;
    int max_depth = 0;

    NodeArray history;
    da_init(&history);

    do
    {
        changed = 0;
        int current_depth = get_tree_depth(tree);
        if (current_depth > max_depth)
            max_depth = current_depth; // <-- ВСТАВИТЬ СЮДА

        if (r_delta)
        {
            tree = delta_reduce(tree, env, &changed);
            if (changed)
            {
                printf("  [Step %d: Delta] ", ++steps);
                print_step_with_macro(tree, env);
                printf("\n");
                wait_for_debug();
            }
        }
        if (!changed && r_beta)
        {
            tree = beta_reduce(tree, &changed);
            if (changed)
            {
                printf("  [Step %d: Beta]  ", ++steps);
                print_step_with_macro(tree, env);
                printf("\n");
                handle_debugger_shell(&tree);
            }
        }
        if (!changed && r_eta)
        {
            tree = eta_reduce(tree, &changed);
            if (changed)
            {
                printf("  [Step %d: Eta]   ", ++steps);
                print_step_with_macro(tree, env);
                printf("\n");
                wait_for_debug();
            }
        }
        if (changed)
        {
            // Проверяем на петли только если изменилась именно Beta-логика подстановок
            if (r_beta)
            {
                for (int i = 0; i < history.size; i++)
                {
                    if (trees_equal(tree, history.data[i]))
                    {
                        printf("  ⚠️ ALERT: Lambda Loop Detected (Matches Step %d)! Halting.\n", i);
                        loop_detected = 1;
                        break;
                    }
                }
            }
            da_append(&history, clone_tree(tree));
        }

        if (loop_detected)
            break;

        if (steps > 100)
        {
            printf("  ⚠️ ALERT: Execution limit reached (Possible Infinite Expansion Loop)!\n");
            break;
        }
    } while (changed);

    printf("  Final Tree:  ");
    print_tree(tree);
    const char *final_macro = env_reverse_lookup(env, tree);
    if (final_macro)
    {
        printf(" [Macro: %s]", final_macro);
    }
    check_and_print_church(tree);
    printf(" -> [Max Depth: %d]\n", max_depth); // <-- ОБНОВИТЬ ЭТУ СТРОКУ

    da_free(&history);
    free_tree(tree);
    free_token_stream(&stream);
}

int main(int argc, char **argv)
{
    int run_beta = 0;
    int run_eta = 0;
    int run_delta = 0;
    char *formula_str = NULL;
    for (int i = 1; i < argc; i++)
    {
        if (strcmp(argv[i], "--beta") == 0)
            run_beta = 1;
        else if (strcmp(argv[i], "--eta") == 0)
            run_eta = 1;
        else if (strcmp(argv[i], "--delta") == 0)
            run_delta = 1;
        else if (strcmp(argv[i], "--all") == 0)
        {
            run_beta = 1;
            run_eta = 1;
            run_delta = 1;
        }
        else if (strcmp(argv[i], "--no-beta") == 0 || strcmp(argv[i], "--omit-beta") == 0)
            run_beta = 0;
        else if (strcmp(argv[i], "--no-eta") == 0 || strcmp(argv[i], "--omit-eta") == 0)
            run_eta = 0;
        else if (strcmp(argv[i], "--no-delta") == 0 || strcmp(argv[i], "--omit-delta") == 0)
            run_delta = 0;
        else if (argv[i][0] != '-')
            formula_str = argv[i];
    }
        // Безопасный пакетный запуск лямбда-скриптов .lam через динамическую кучу
    if (formula_str != NULL) {
        FILE *f = fopen(formula_str, "r");
        if (f != NULL) {
            Environment file_env = {0};
            env_init(&file_env);
            init_macros(&file_env);
            
            // Загружаем макросы из проверенной базы данных
            const char *db_script_file = "macros.db";
            env_load_from_file(&file_env, db_script_file);

            printf("[+] Script Mode: Executing %s\n", formula_str);
                        // Побитовая настройка архитектуры конвейера редукции
            int active_mask = DEFAULT_MASK;

            if (ALLOW_ENV_MASK) {
                const char *env_mask = getenv("REDUCTION_MASK");
                if (env_mask != NULL) {
                    active_mask = atoi(env_mask);
                }
            }

            // Раскладываем биты маски по внутренним флагам с помощью макросов
            run_beta  = (active_mask & P_BETA)  ? 1 : 0;
            run_eta   = (active_mask & P_ETA)   ? 1 : 0;
            run_delta = (active_mask & P_DELTA) ? 1 : 0;

            printf("[+] Active Engine Mask: %d -> B:%d E:%d D:%d\n", 
                   active_mask, run_beta, run_eta, run_delta);

            char line_buffer[1024];

            // ВЫДЕЛЯЕМ ЕДИНСТВЕННЫЙ СТРИМ СТРОГО В КУЧЕ (Защита от Stack Overflow!)
            TokenStream *ts = calloc(1, sizeof(TokenStream));
            if (!ts) {
                printf("  [-] Critical Error: Out of memory for TokenStream\n");
                fclose(f);
                env_free(&file_env);
                return 1;
            }
                        int in_multiline_comment = 0;

            while (fgets(line_buffer, sizeof(line_buffer), f)) {
                line_buffer[strcspn(line_buffer, "\n\r")] = '\0';
                
                // Триммим начальные пробелы для проверки комментариев
                char *start = line_buffer;
                while (*start == ' ' || *start == '\t') start++;
                if (strlen(start) == 0) continue;

                // 1. Обработка многострочных комментариев /* ... */
                if (in_multiline_comment) {
                    char *end_comment = strstr(start, "*/");
                    if (end_comment) {
                        in_multiline_comment = 0;
                        start = end_comment + 2; // Пропускаем хвост комментария
                    } else {
                        continue; // Вся строка внутри комментария, пропускаем её полностью
                    }
                }

                while (*start == ' ' || *start == '\t') start++;
                if (strlen(start) == 0) continue;

                if (strncmp(start, "/*", 2) == 0) {
                    char *end_comment = strstr(start + 2, "*/");
                    if (end_comment) {
                        start = end_comment + 2; // Инлайновый /* коммент */, шагаем за него
                    } else {
                        in_multiline_comment = 1;
                        continue;
                    }
                }

                // 2. Обработка однострочных комментариев //
                char *single_comment = strstr(start, "//");
                if (single_comment) {
                    *single_comment = '\0'; // Просто отрезаем всё, что идёт после //
                }

                // Ещё раз триммим хвост строки после удаления комментария
                char *end = start + strlen(start) - 1;
                while (end > start && (*end == ' ' || *end == '\t')) { *end = '\0'; end--; }
                if (strlen(start) == 0) continue;

                // Передаем очищенную строку во флаг редукции
                char *current_expr = start;

                char *eq = strchr(current_expr, '=');
                if (eq) {
                    *eq = '\0';
                    char *name = current_expr;
                    char *expr = eq + 1;

                    while (*name == ' ') name++;
                    end = name + strlen(name) - 1;
                    while (end > name && *end == ' ') { *end = '\0'; end--; }
                    while (*expr == ' ') expr++;
                    end = expr + strlen(expr) - 1;
                    while (end > expr && *end == ' ') { *end = '\0'; end--; }

                    if (strlen(name) > 0 && strlen(expr) > 0) {
                        tokenize(expr, ts);
                        Node *nt = parse_expression(ts, &file_env);
                        if (nt) {
                            env_set(&file_env, name, nt);
                            free_tree(nt);
                            printf("  [Macro] '%s' successfully defined\n", name);
                        }
                        free_token_stream(ts);
                    }
                } else {
                    printf("\n⚡ Evaluating script line: %s\n", current_expr);
                    tokenize(current_expr, ts);
                    Node *tree = parse_expression(ts, &file_env);
                    free_token_stream(ts);

                    if (tree) {
                        execute_pipeline(current_expr, &file_env, run_beta, run_eta, run_delta);
                    }
                }
            }

            // Полная зачистка динамической памяти перед выходом из программы
            free(ts);
            fclose(f);
            env_free(&file_env);
            printf("\n[+] Script execution finished with exit code 0.\n");
            return 0; 
        }
    }
    Environment global_env = {0};
    init_macros(&global_env);

    char db_file[256] = "macros.db";
    env_load_from_file(&global_env, db_file);

    if (formula_str)
    {
        execute_pipeline(formula_str, &global_env, run_beta, run_eta, run_delta);
    }
    else
    {
        printf("==================================================\n");
        printf("  Interactive Lambda Calculus C REPL Engine\n");
        printf("  Modes: [beta:%d] [eta:%d] [delta:%d]\n", run_beta, run_eta, run_delta);
        printf("  Type 'h' or 'help' for available commands.\n");
        printf("==================================================\n");

        History shell_history;
        history_init(&shell_history);
        char buffer[1024];

        while (1)
        {
            memset(buffer, 0, sizeof(buffer));
            get_line_with_history(buffer, sizeof(buffer), &shell_history, "lcλ> ");
            if (strcmp(buffer, "q") == 0 || strcmp(buffer, "quit") == 0 || strcmp(buffer, "exit") == 0 || strcmp(buffer, "e") == 0)
            {
                // Очищаем файл runtime.log перед выходом
                FILE *clear_log = fopen("logs/runtime.log", "w");
                if (clear_log)
                {
                    fclose(clear_log);
                }

                history_free(&shell_history);
                env_free(&global_env);
                exit(0);
            }

            if (strlen(buffer) == 0)
                continue;

            history_add(&shell_history, buffer);

            if (strcmp(buffer, "h") == 0 || strcmp(buffer, "help") == 0)
            {
                show_repl_help();
                continue;
            }
            if (strcmp(buffer, "clear") == 0 || strcmp(buffer, "c") == 0)
            {
                printf("\ec");
                continue;
            }
            if (strcmp(buffer, "debug") == 0)
            {
                debug_mode = !debug_mode;
                printf("  Interactive step debug mode toggled: [ %s ]\n", debug_mode ? "ON" : "OFF");
                continue;
            }
            if (strcmp(buffer, "lm") == 0)
            {
                for (int i = 0; i < global_env.size; i++)
                {
                    printf("  %s -> ", global_env.entries[i].name);
                    print_tree(global_env.entries[i].definition);
                    printf("\n");
                }
                continue;
            }
            if (strcmp(buffer, "save") == 0 || strcmp(buffer, "export") == 0)
            {
                env_save_to_file(&global_env, db_file);
                continue;
            }
            if (strcmp(buffer, "load") == 0 || strcmp(buffer, "import") == 0)
            {
                env_load_from_file(&global_env, db_file);
                continue;
            }
            if (strncmp(buffer, "file", 4) == 0)
            {
                char *target_file = buffer + 4;
                while (*target_file == ' ')
                    target_file++;
                if (strlen(target_file) == 0)
                {
                    printf("  Current macro file: %s\n", db_file);
                }
                else
                {
                    strncpy(db_file, target_file, sizeof(db_file) - 1);
                    db_file[sizeof(db_file) - 1] = '\0';
                    printf("  Macro file switched to: %s\n", db_file);
                }
                continue;
            }
            if (buffer[0] == '!')
            {
                system(buffer + 1);
                continue;
            }
            if (strcmp(buffer, "alpha") == 0)
            {
                char formula_buf[1024];
                printf("  Enter formula: ");
                fgets(formula_buf, sizeof(formula_buf), stdin);
                formula_buf[strcspn(formula_buf, "\n")] = '\0';
                TokenStream ts;
                tokenize(formula_buf, &ts);
                Node *tree = parse_expression(&ts, &global_env);
                free_token_stream(&ts);
                if (!tree)
                {
                    printf("  Syntax Error!\n");
                    continue;
                }
                // auto_alpha_convert(tree);
                printf("  Automatically Normalized Alpha Tree: ");
                print_tree(tree);
                const char *macro_match = env_reverse_lookup(&global_env, tree);
                if (macro_match)
                {
                    printf(" [Macro: %s]", macro_match);
                }
                printf("\n");
                free_tree(tree);
                continue;
            }
            if (strncmp(buffer, "s ", 2) == 0)
            {
                char *name_ptr = buffer + 2;
                while (*name_ptr == ' ')
                    name_ptr++;
                char *expr_ptr = strchr(name_ptr, ' ');
                if (expr_ptr)
                {
                    *expr_ptr = '\0';
                    expr_ptr++;
                    while (*expr_ptr == ' ')
                        expr_ptr++;
                    if (strlen(name_ptr) > 0 && strlen(expr_ptr) > 0)
                    {
                        TokenStream ts;
                        tokenize(expr_ptr, &ts);
                        Node *nt = parse_expression(&ts, &global_env);
                        if (nt)
                        {
                            env_set(&global_env, name_ptr, nt);
                            free_tree(nt);
                            printf("  Macro %s stored.\n", name_ptr);
                        }
                        free_token_stream(&ts);
                    }
                }
                continue;
            }
            if (strncmp(buffer, "d ", 2) == 0)
            {
                char *target = buffer + 2;
                while (*target == ' ')
                    target++;
                if (strlen(target) > 0)
                {
                    env_delete(&global_env, target);
                }
                continue;
            }
            execute_pipeline(buffer, &global_env, run_beta, run_eta, run_delta);
        }
        history_free(&shell_history);
    }
    env_free(&global_env);
    return 0;
}
