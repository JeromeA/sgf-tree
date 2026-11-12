#include "sgf.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
int main(void) {
  const char *text = "(;GM[1]AB[aa][bb]C[a\\]b\\\\c\\\nend];B[cc](;W[dd]XX["
                     "unknown])(;W[ee];B[]))(;C[second])";
  sgf_error e;
  sgf_collection *c = sgf_parse(text, strlen(text), &e);
  assert(c);
  assert(!strcmp(sgf_get(c->trees, "C"), "a]b\\cend"));
  assert(sgf_property_get(c->trees, "AB")->count == 2);
  assert(c->trees->child->child->next->child);
  assert(c->trees->next);
  assert(sgf_set(c->trees->child, "GFA", "{\"moves\":[1,2]}"));
  assert(sgf_set(c->trees, "C", sgf_get(c->trees, "C")));
  char *s = sgf_serialize(c);
  assert(s);
  sgf_collection *d = sgf_parse(s, strlen(s), &e);
  assert(d);
  char *t = sgf_serialize(d);
  assert(!strcmp(s, t));
  free(s);
  free(t);
  sgf_free(c);
  sgf_free(d);
  s = malloc(1024);
  for (int i = 0; i < 129; i++) {
    s[i * 2] = '(';
    s[i * 2 + 1] = ';';
  }
  for (int i = 0; i < 129; i++)
    s[258 + i] = ')';
  s[387] = 0;
  c = sgf_parse(s, strlen(s), &e);
  assert(c);
  t = sgf_serialize(c);
  assert(t);
  free(t);
  sgf_free(c);
  s[258] = '(';
  s[259] = ';';
  for (int i = 0; i < 130; i++)
    s[260 + i] = ')';
  s[390] = 0;
  assert(!sgf_parse(s, strlen(s), &e));
  free(s);
  const char *bad[] = {"",     "(;C[unfinished)", "(;B[aa]B[bb])", "(;A[x]",
                       "(())", "(;C[x])junk"};
  for (size_t i = 0; i < sizeof(bad) / sizeof(*bad); i++) {
    assert(!sgf_parse(bad[i], strlen(bad[i]), &e));
    assert(*e.message);
  }
  size_t count = 20000;
  s = malloc(count * 2 + 4);
  s[0] = '(';
  for (size_t i = 0; i < count; i++) {
    s[1 + i * 2] = ';';
    s[2 + i * 2] = ' ';
  }
  s[1 + count * 2] = ')';
  s[2 + count * 2] = 0;
  c = sgf_parse(s, strlen(s), &e);
  assert(c);
  t = sgf_serialize(c);
  assert(t);
  free(t);
  sgf_free(c);
  free(s);
  return 0;
}
