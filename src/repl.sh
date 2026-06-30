#!/usr/bin/env bash

ENGINE="nf"
MACROS_FILE="macros.db"
declare -A MACROS

init_macros() {
    MACROS["cy"]="0001000110011010000110011010"
    MACROS["cs"]="00000001011110100111010"
    MACROS["ct"]="0000110"
    MACROS["cf"]="000010"

    if [ -f "$MACROS_FILE" ]; then
        while IFS='=' read -r key value; do
            if [ -n "$key" ] && [ -n "$value" ]; then
                MACROS["$key"]="$value"
            fi
        done < "$MACROS_FILE"
    fi
}

show_help() {
    echo "=========================================================="
    echo "  Доступные команды:"
    echo "  • h             - Показать эту справку"
    echo "  • lm            - Вывести список всех макросов"
    echo "  • mode          - Переключить движок [nf <-> uni]"
    echo "  • clear / c     - Очистить экран и буфер прокрутки"
    echo "  • file NEW_NAME - Посмотреть или изменить файл макросов"
    echo "  • ! COMMAND     - Запустить команду в Bash подоболочке"
    echo "  • s NAME EXPR   - Создать/обновить макрос"
    echo "  • save / export - Записать макросы в текущий файл"
    echo "  • load / import - Считать макросы из текущего файла"
    echo "  • q/quit/exit/e - Выйти из REPL"
    echo "=========================================================="
    echo "  Синтаксис текста:"
    echo "  • \\ или L     - Абстракция (лямбда)"
    echo "  • A или a     - Аппликация (применение)"
    echo "  • cy / cs     - Встроенные макросы Y и S"
    echo "  • ct / cf     - Встроенные макросы TRUE и FALSE"
    echo "  • ;           - Разделитель команд в одной строке"
    echo "  • Числа       - Индексы Де Брёйна (1 -> 10, 2 -> 110...)"
    echo "=========================================================="
}

process_arguments() {
    while [[ $# -gt 0 ]]; do
        case "$1" in
            -m|--mode)
                if [ "$2" = "nf" ] || [ "$2" = "uni" ]; then
                    ENGINE="$2"
                fi
                shift 2
                ;;
            -f|--file)
                if [ -n "$2" ]; then
                    MACROS_FILE="$2"
                fi
                shift 2
                ;;
            *)
                echo "Usage: $0 [-m/--mode nf|uni] [-f/--file filepath]"
                exit 1
                ;;
        esac
    done
}

compile_tokens() {
    local raw_input="$1"
    local bits=""
    
    for token in $raw_input; do
        if [ -n "${MACROS[$token]}" ]; then
            bits="${bits}${MACROS[$token]}"
            continue
        fi

        local len=${#token}
        for (( i=0; i<$len; i++ )); do
            local char="${token:$i:1}"
            case "$char" in
                "\\"|"L"|"l")
                    bits="${bits}00"
                    ;;
                "A"|"a")
                    bits="${bits}01"
                    ;;
                0)
                    bits="${bits}0"
                    ;;
                [1-9])
                    local ones=""
                    for ((j=0; j<$char; j++)); do
                        ones="${ones}1"
                    done
                    bits="${bits}${ones}0"
                    ;;
                *)
                    bits="${bits}${char}"
                    ;;
            esac
        done
    done
    echo "$bits" | tr -d '[:space:]'
}

process_commands() {
    local input="$1"
    local clean_cmd
    clean_cmd=$(echo "$input" | tr -d '[:space:]')

    if [[ "$input" =~ ^\! ]]; then
        local bash_cmd
        bash_cmd=$(echo "$input" | sed 's/^![[:space:]]*//')
        ( eval "$bash_cmd" )
        return 0
    fi

    if [ "$clean_cmd" = "q" ] || [ "$clean_cmd" = "quit" ] || [ "$clean_cmd" = "exit" ] || [ "$clean_cmd" = "e" ]; then
        echo "Exiting REPL workspace."
        exit 0
    fi

    if [ "$clean_cmd" = "h" ]; then
        show_help
        return 0
    fi

    if [ "$clean_cmd" = "lm" ]; then
        echo "=========================================================="
        echo "  Текущие макросы в памяти:"
        for key in "${!MACROS[@]}"; do
            echo "  • $key -> ${MACROS[$key]}"
        done
        echo "=========================================================="
        return 0
    fi

    if [ "$clean_cmd" = "clear" ] || [ "$clean_cmd" = "c" ]; then
        printf "\ec"
        return 0
    fi

    if [ "$clean_cmd" = "mode" ]; then
        if [ "$ENGINE" = "nf" ]; then
            ENGINE="uni"
        else
            ENGINE="nf"
        fi
        echo "Engine swapped to: [ $ENGINE ]"
        return 0
    fi

    if [ "$clean_cmd" = "save" ] || [ "$clean_cmd" = "export" ]; then
        > "$MACROS_FILE"
        for key in "${!MACROS[@]}"; do
            echo "$key=${MACROS[$key]}" >> "$MACROS_FILE"
        done
        echo "Macros successfully exported to: $MACROS_FILE"
        return 0
    fi

    if [ "$clean_cmd" = "load" ] || [ "$clean_cmd" = "import" ]; then
        if [ -f "$MACROS_FILE" ]; then
            while IFS='=' read -r key value; do
                if [ -n "$key" ] && [ -n "$value" ]; then
                    MACROS["$key"]="$value"
                fi
            done < "$MACROS_FILE"
            echo "Macros successfully imported from: $MACROS_FILE"
        else
            echo "Error: File $MACROS_FILE not found!"
        fi
        return 0
    fi

    local first_word
    first_word=$(echo "$input" | awk '{print $1}')
    
    if [ "$first_word" = "file" ]; then
        local target_file
        target_file=$(echo "$input" | awk '{print $2}')
        if [ -z "$target_file" ]; then
            echo "Current target file: $MACROS_FILE"
        else
            MACROS_FILE="$target_file"
            echo "Target file switched to: $MACROS_FILE"
        fi
        return 0
    fi

    if [ "$first_word" = "s" ]; then
        local macro_name macro_expr compiled_macro_bits
        macro_name=$(echo "$input" | awk '{print $2}')
        macro_expr=$(echo "$input" | cut -d' ' -f3-)
        
        if [ -z "$macro_name" ] || [ -z "$macro_expr" ]; then
            echo "Usage: s NAME EXPR"
            return 0
        fi
        
        compiled_macro_bits=$(compile_tokens "$macro_expr")
        if [[ "$compiled_macro_bits" =~ ^[01]+$ ]]; then
            MACROS["$macro_name"]="$compiled_macro_bits"
            echo "Stored macro '$macro_name' -> $macro_expr ($compiled_macro_bits)"
        else
            echo "Failed to compile macro body! Check syntax."
        fi
        return 0
    fi

    return 1
}

execute_single_expression() {
    local single_input="$1"
    
    process_commands "$single_input"
    local status=$?
    if [ $status -eq 0 ]; then
        return 0
    fi

    local clean_bits
    clean_bits=$(compile_tokens "$single_input")

    if [[ ! "$clean_bits" =~ ^[01]+$ ]]; then
        echo "Invalid expression syntax!"
        return 1
    fi

    if [ "$ENGINE" = "uni" ]; then
        echo -n "${clean_bits}0" | ../build/uni -b
    else
        echo -n "$clean_bits" | ../build/nf
    fi
}

run_repl_loop() {
    while true; do
        read -r -p "blc($ENGINE:$MACROS_FILE)λ> " input
        if [ -z "$input" ]; then
            continue
        fi

        IFS=';' read -ra COMMANDS <<< "$input"
        for cmd in "${COMMANDS[@]}"; do
            cmd=$(echo "$cmd" | sed -e 's/^[[:space:]]*//' -e 's/[[:space:]]*$//')
            if [ -n "$cmd" ]; then
                execute_single_expression "$cmd"
            fi
        done
    done
}

main() {
    process_arguments "$@"
    init_macros

    echo "=========================================================="
    echo "  Binary Lambda Calculus Compiler & REPL"
    echo "  Current Mode: [ $ENGINE ]"
    echo "  Current File: [ $MACROS_FILE ]"
    echo "  Type 'h' for help."
    echo "=========================================================="

    if [ ! -f "../build/uni" ] || [ ! -f "../build/nf" ]; then
        echo "Error: uni or nf missing!"
        exit 1
    fi

    run_repl_loop
}

main "$@"
