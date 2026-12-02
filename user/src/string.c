#include "include/string.h"

int strcmp(char *str1, char *str2) {
  char idx1, idx2;

  if (!str1)
    return -((int)(*str2));
  if (!str2)
    return (int)(*str1);

  idx1 = 0;
  idx2 = 0;
  while (str1[idx1] != (char)0 && str2[idx2] != (char)0 &&
         str1[idx1] == str2[idx2]) {

    idx1++;
    idx2++;
  }

  return str1[idx1] - str2[idx2];
}

/* Splits the string into tokens by the characters in div. Each delimiter found
 * is overwritten with '\0', so the input string is modified.
 *
 * str: the string to tokenize on the first call, or NULL to continue with the
 *      previous string. Returns the start of the next token, or NULL when no
 *      tokens are left. A leading delimiter gives an empty first token.
 */
char *last_end = (char *)0;

char *strtok(char *str, const char *div) {
  char *tok;
  char idx;
  char dividx;

  if (str) {
    last_end = str;
  } else if (!last_end) {
    return (char *)0;
  }

  if (!*last_end) {
    last_end = (char *)0;
    return (char *)0;
  }

  tok = last_end;
  idx = 0;
  while (last_end[idx]) {
    dividx = 0;
    while (div[dividx]) {
      if (div[dividx] == last_end[idx]) {
        last_end[idx] = (char)0;
        last_end += idx + 1;
        if (*last_end == (char)0)
          last_end = (char *)0;
        return tok;
      }
      dividx++;
    }
    idx++;
  }

  /* Reached the terminating '\0': this is the last token */
  last_end = (char *)0;
  return tok;
}
