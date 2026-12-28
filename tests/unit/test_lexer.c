#include "lexhelper.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

void test_new_token(void) {
    Token token = newToken(TOKEN_RETURN, "return", 6);

    assert(token != NULL);
    assert(getKind(token) == TOKEN_RETURN);
    assert(strcmp(getTokenName(token), "return") == 0);

    freeToken(&token);
}

int main(void) {
    test_new_token();

    printf("All lexer tests passed.\n");

    return 0;
}