// ==========================================================================
// test_string.c — strcmp and strtok on the target (test: string)
//
// strtok writes '\0' over each delimiter, so its input must be a writable
// array (static here), not a string literal.
// ==========================================================================
#include "include/syslib.h"
#include "include/string.h"

static void put_int(int v) {
	char buf[6];
	unsigned int u;
	unsigned char n = 0;
	if (v < 0) { putchar('-'); u = (unsigned int)-v; }
	else       { u = (unsigned int)v; }
	do { buf[n++] = (char)('0' + u % 10); u /= 10; } while (u);
	while (n) putchar(buf[--n]);
}

static void put_tok(char *t) {
	fputs("tok=[", stdout);
	if (t) fputs(t, stdout);
	puts("]");
}

int main(void) {
	static char s[] = "a b!c d";
	static char lead[] = " a b";
	char *t;

	fputs("cmp1=", stdout); put_int(strcmp("ab", "abc")); putchar('\n');
	fputs("cmp2=", stdout); put_int(strcmp("", "x"));     putchar('\n');
	fputs("cmp3=", stdout); put_int(strcmp("a", "b"));    putchar('\n');
	fputs("cmp4=", stdout); put_int(strcmp("abc", "abc")); putchar('\n');
	fputs("cmp5=", stdout); put_int(strcmp("b", "a"));    putchar('\n');

	t = strtok(s, " ");
	while (t) { put_tok(t); t = strtok(0, " "); }

	t = strtok(lead, " ");
	while (t) { fputs("lead=[", stdout); fputs(t, stdout); puts("]"); t = strtok(0, " "); }

	t = strtok(0, " ");
	puts(t ? "end=BAD" : "end=NULL");
	return 0;
}
