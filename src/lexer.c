#include "lexer.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Read a whole line, including spaces, without a fixed command length. */
char *get_input(void) {
    size_t length = 0;
    size_t capacity = 128;
    char *buffer = malloc(capacity);
    if (!buffer) {
        return NULL;
    }
    int c;
    while ((c = getchar()) != EOF && c != '\n') {
        if (length + 1 >= capacity) {
            capacity *= 2;
            char *larger = realloc(buffer, capacity);
            if (!larger) {
                free(buffer);
                return NULL;
            }
            buffer = larger;
        }
        buffer[length++] = (char)c;
    }
    if (c == EOF && length == 0) {
        free(buffer);
        return NULL;
    }
    buffer[length] = '\0';
    return buffer;
}

void free_tokens(tokenlist *tokens) {
    if (!tokens) {
        return;
    }
    for (size_t i = 0; i < tokens->size; i++) {
        free(tokens->items[i]);
    }
    free(tokens->items);
    free(tokens);
}

static int add_token(tokenlist *tokens, const char *start, size_t length) {
    char **items = realloc(tokens->items, (tokens->size + 2) * sizeof(*items));
    if (!items) {
        return 0;
    }
    tokens->items = items;
    char *item = malloc(length + 1);
    if (!item) {
        return 0;
    }
    memcpy(item, start, length);
    item[length] = '\0';
    tokens->items[tokens->size++] = item;
    tokens->items[tokens->size] = NULL;
    return 1;
}

/* Keep quoted strings together for the write command. */
tokenlist *get_tokens(char *input) {
    tokenlist *tokens = calloc(1, sizeof(*tokens));
    if (!tokens) {
        return NULL;
    }
    char *p = input;
    while (*p) {
        while (isspace((unsigned char)*p)) {
            p++;
        }
        if (!*p) {
            break;
        }
        /* Preserve the quotation marks so write can validate its syntax. */
        char *start = p;
        if (*p == '"') {
            p++;
            while (*p && *p != '"') {
                p++;
            }
            if (!*p || (p[1] && !isspace((unsigned char)p[1]))) {
                free_tokens(tokens);
                return NULL;
            }
            p++;
        } else {
            while (*p && !isspace((unsigned char)*p)) {
                p++;
            }
        }
        if (!add_token(tokens, start, (size_t)(p - start))) {
            free_tokens(tokens);
            return NULL;
        }
    }
    return tokens;
}
