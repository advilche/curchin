#include "lexhelper.h"

typedef struct TokenObj {
  TokenType type;
  Token prev;
  Token next;

  const char *start;
  char *name;
  size_t length;
} TokenObj;

typedef struct TokenArrayObj {
  Token front;
  Token back;

  size_t length;
} TokenArrayObj;

/*** Constructors-Destructors ***/

Token newToken(TokenType type, const char *start, size_t length) {
  Token t = malloc(sizeof(*t));

  if (t == NULL) {
    fprintf(stderr, "Failed to allocate token\n");
    exit(EXIT_FAILURE);
  }

  t->name = malloc(length + 1);

  if (t->name == NULL) {
    free(t);
    fprintf(stderr, "Failed to allocate token name\n");
    exit(EXIT_FAILURE);
  }

  memcpy(t->name, start, length);
  t->name[length] = '\0';

  t->type = type;
  t->start = start;
  t->length = length;
  t->prev = NULL;
  t->next = NULL;

  return t;
}

void freeToken(Token *pT) {
  if (pT != NULL && *pT != NULL) {
    free((*pT)->name);
    free(*pT);
    *pT = NULL;
  }
}

TokenArray newTokenArray() {
  TokenArray tArray;

  tArray = malloc(sizeof(TokenArrayObj));

  if (tArray == NULL)
    return NULL;

  tArray->front = NULL;
  tArray->back = NULL;

  tArray->length = 0;

  return tArray;
}

void freeTokenArray(TokenArray *pTA) {
  if (pTA != NULL && *pTA != NULL) {
    while (length(*pTA) > 0) {
      deleteFront(*pTA);
    }

    free(*pTA);
    *pTA = NULL;
  }
}

/*** Access Functions ***/

const char *getTokenName(Token token) {
  assert(token != NULL);
  return token->name;
}

char *copyTokenName(Token token) {
  char *name = malloc(token->length + 1);

  if (name == NULL) {
    fprintf(stderr, "Failed to allocate token name\n");
    exit(EXIT_FAILURE);
  }

  memcpy(name, token->start, token->length);
  name[token->length] = '\0';

  return name;
}

size_t length(TokenArray tA) { return tA->length; }

Token getFront(TokenArray tokens) {
  if (tokens == NULL)
    return NULL;

  return tokens->front;
}

Token getBack(TokenArray tokens) {
  if (tokens == NULL)
    return NULL;
  return tokens->back;
}

Token getNext(Token token) {
  if (token == NULL)
    return NULL;
  return token->next;
}

TokenType getKind(Token token) {
  if (token == NULL)
    exit(EXIT_FAILURE);
  return token->type;
}

/*** Manipulation procedures ***/

void appendToken(TokenArray tA, Token t) {
  if (tA == NULL) {
    printf(
        "Token Array Error: calling append() on NULL Token Array reference\n");
    exit(EXIT_FAILURE);
  }

  if (t == NULL) {
    printf("Token Error: calling append() on NULL Token reference\n");
    exit(EXIT_FAILURE);
  }

  if (tA->length == 0) {
    tA->front = t;
    tA->back = t;
  } else {
    t->prev = tA->back;
    tA->back->next = t;
    tA->back = t;
  }
  tA->length += 1;
}

void deleteFront(TokenArray tA) {
  if (tA == NULL || tA->length == 0) {
    fprintf(stderr, "Cannot delete from a null or empty token array\n");
    exit(EXIT_FAILURE);
  }

  Token t = tA->front;
  tA->front = t->next;

  if (tA->front != NULL) {
    tA->front->prev = NULL;
  } else {
    tA->back = NULL;
  }

  tA->length--;
  freeToken(&t);
}

/*** Other Functions ***/
void printToken(Token token) {
  printf("\n");
  printf("Type: %s\n", tokenTypeToString(token->type));
  printf("Text: %.*s\n", (int)token->length, token->start);
  printf("Length: %zu\n", token->length);
  printf("\n");
}

void printTokenArray(FILE *out, TokenArray tA) {
  Token current = tA->front;
  while (current != NULL) {
    printToken(current);
    current = current->next;
  }
  fprintf(out, "\n");
}

TokenArray copyTokenArray(TokenArray tA) {
  assert(tA != NULL);

  TokenArray copy = newTokenArray();

  if (copy == NULL) {
    fprintf(stderr, "Failed to allocate token array\n");
    exit(EXIT_FAILURE);
  }

  for (Token current = tA->front; current != NULL; current = current->next) {
    Token duplicate = newToken(current->type, current->start, current->length);

    appendToken(copy, duplicate);
  }

  return copy;
}

bool is_semi_colon(uint32_t val) { return (val == ';'); }
bool is_apostrophe(uint32_t val) { return (val) == '\''; }
bool is_eof(uint32_t val) { return (val) == '\0'; }
bool is_left_paren(uint32_t val) { return (val == '('); }
bool is_right_paren(uint32_t val) { return (val == ')'); }
bool is_left_brace(uint32_t val) { return (val) == '{'; }
bool is_right_brace(uint32_t val) { return (val) == '}'; }
bool is_right_bracket(uint32_t val) { return (val) == ']'; }
bool is_left_bracket(uint32_t val) { return (val) == '['; }
bool is_digit_u32(uint32_t val) { return (val >= '0' && val <= '9'); }
bool is_plus(uint32_t val) {return (val) == '+';}
bool is_minus(uint32_t val) {return (val) == '-';}
bool is_star(uint32_t val) { return val == '*'; }
bool is_slash(uint32_t val) { return val == '/'; }

const char *tokenTypeToString(TokenType type) {
  switch (type) {
  case TOKEN_RETURN:
    return "return";

  case TOKEN_INT:
    return "int";

  case TOKEN_VOID:
    return "void";

  case TOKEN_IDENTIFIER:
    return "identifier";

  case TOKEN_SEMI_COLON:
    return "semi colon";

  case TOKEN_LEFT_PAREN:
    return "left paren";

  case TOKEN_RIGHT_PAREN:
    return "right paren";

  case TOKEN_LEFT_CURLY:
    return "left curly";

  case TOKEN_RIGHT_CURLY:
    return "right curly";

  case TOKEN_LEFT_BRACKET:
    return "left bracket";

  case TOKEN_RIGHT_BRACKET:
    return "right bracket";

  case TOKEN_SPECIAL:
    return "special";

  case TOKEN_INTEGER:
    return "integer";

  case TOKEN_OP:
    return "operator";

  case TOKEN_EOF:
    return "eof";

  case TOKEN_PLUS:
    return "plus";

  case TOKEN_MINUS:
    return "minus";

  case TOKEN_STAR:
    return "star";

  case TOKEN_SLASH:
    return "slash";

  default:
    return "UNKNOWN";
  }
}

char *read_file_to_string(const char *filepath) {
  int fd = open(filepath, O_RDONLY);
  if (fd == -1) {
    perror("Error opening file");
    return NULL;
  }

  struct stat sb;
  if (fstat(fd, &sb) == -1) {
    perror("Error getting file stats");
    close(fd);
    return NULL;
  }

  size_t file_size = sb.st_size;
  char *buffer = malloc(file_size + 1);
  if (buffer == NULL) {
    perror("Memory allocation failed");
    close(fd);
    return NULL;
  }

  size_t total_read = 0;
  ssize_t bytes_read;

  while (total_read < file_size) {
    bytes_read = read(fd, buffer + total_read, file_size - total_read);

    if (bytes_read == -1) {
      perror("Error reading file");
      free(buffer);
      close(fd);
      return NULL;
    }

    if (bytes_read == 0) {
      break;
    }

    total_read += bytes_read;
  }

  buffer[total_read] = '\0';

  close(fd);

  return buffer;
}
