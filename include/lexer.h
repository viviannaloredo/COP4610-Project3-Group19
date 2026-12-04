#ifndef LEXER_H
#define LEXER_H

#include <stddef.h>

typedef struct {
    char **items;
    size_t size;
} tokenlist;

char *get_input(void);
tokenlist *get_tokens(char *input);
void free_tokens(tokenlist *tokens);

#endif
