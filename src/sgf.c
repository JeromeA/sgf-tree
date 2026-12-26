#include "sgf.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  char *s;
  size_t n, cap;
  int failed;
} buffer;
static void put(buffer *b, char c) {
  if (b->failed)
    return;
  if (b->n + 1 >= b->cap) {
    size_t cap = b->cap ? b->cap * 2 : 128;
    char *s = realloc(b->s, cap);
    if (!s) {
      b->failed = 1;
      return;
    }
    b->s = s;
    b->cap = cap;
  }
  b->s[b->n++] = c;
  b->s[b->n] = 0;
}
static char *copy(const char *s) {
  size_t n = strlen(s) + 1;
  char *p = malloc(n);
  if (p)
    memcpy(p, s, n);
  return p;
}
const sgf_property *sgf_property_get(const sgf_node *n, const char *key) {
  if (n)
    for (sgf_property *p = n->properties; p; p = p->next)
      if (!strcmp(p->name, key))
        return p;
  return NULL;
}
const char *sgf_get(const sgf_node *n, const char *key) {
  const sgf_property *p = sgf_property_get(n, key);
  return p && p->count ? p->values[0] : NULL;
}
static void prop_free(sgf_property *p) {
  for (size_t i = 0; i < p->count; i++)
    free(p->values[i]);
  free(p->values);
  free(p->name);
  free(p);
}
void sgf_remove(sgf_node *n, const char *key) {
  sgf_property **p = &n->properties;
  while (*p) {
    if (!strcmp((*p)->name, key)) {
      sgf_property *old = *p;
      *p = old->next;
      prop_free(old);
      return;
    }
    p = &(*p)->next;
  }
}
int sgf_append(sgf_node *n, const char *key, const char *value) {
  if (!n || !key || !*key || !value)
    return 0;
  for (const char *k = key; *k; k++)
    if (*k < 'A' || *k > 'Z')
      return 0;
  sgf_property *p = (sgf_property *)sgf_property_get(n, key);
  if (!p) {
    p = calloc(1, sizeof(*p));
    if (!p)
      return 0;
    p->name = copy(key);
    if (!p->name) {
      free(p);
      return 0;
    }
    sgf_property **tail = &n->properties;
    while (*tail)
      tail = &(*tail)->next;
    *tail = p;
  }
  char *v = copy(value);
  if (!v)
    return 0;
  char **values = realloc(p->values, (p->count + 1) * sizeof(*values));
  if (!values) {
    free(v);
    return 0;
  }
  p->values = values;
  p->values[p->count++] = v;
  return 1;
}
int sgf_set(sgf_node *n, const char *key, const char *value) {
  if (!n || !key || !value)
    return 0;
  /* Construct before replacing, so aliasing borrowed values and allocation
   * failures cannot destroy the existing property. */
  sgf_node temporary = {0};
  if (!sgf_append(&temporary, key, value)) {
    if (temporary.properties)
      prop_free(temporary.properties);
    return 0;
  }
  sgf_property **at = &n->properties;
  while (*at && strcmp((*at)->name, key))
    at = &(*at)->next;
  sgf_property *old = *at;
  temporary.properties->next = old ? old->next : NULL;
  *at = temporary.properties;
  if (old)
    prop_free(old);
  return 1;
}
sgf_node *sgf_add_child(sgf_node *parent) {
  sgf_node *n = calloc(1, sizeof(*n));
  if (!n)
    return NULL;
  n->parent = parent;
  if (parent) {
    sgf_node **tail = &parent->child;
    while (*tail)
      tail = &(*tail)->next;
    *tail = n;
  }
  return n;
}
/* Iterative postorder destruction also handles very long game sequences. */
static void tree_free(sgf_node *root) {
  sgf_node *n = root;
  while (n) {
    if (n->child) {
      sgf_node *c = n->child;
      n->child = NULL;
      n = c;
      continue;
    }
    sgf_node *next = n->next ? n->next : n->parent;
    sgf_property *p = n->properties;
    while (p) {
      sgf_property *q = p->next;
      prop_free(p);
      p = q;
    }
    free(n);
    n = next;
  }
}
void sgf_free(sgf_collection *c) {
  if (c) {
    tree_free(c->trees);
    free(c);
  }
}
typedef struct {
  const char *s;
  size_t n, i, nodes, max_depth;
  sgf_error *err;
  int failed;
} parser;
static void fail(parser *p, const char *message) {
  if (!p->failed && p->err) {
    p->err->offset = p->i;
    snprintf(p->err->message, sizeof(p->err->message), "%s", message);
  }
  p->failed = 1;
}
static void space(parser *p) {
  while (p->i < p->n && isspace((unsigned char)p->s[p->i]))
    p->i++;
}
static char *value(parser *p) {
  buffer b = {0};
  p->i++;
  while (p->i < p->n) {
    char c = p->s[p->i++];
    if (c == ']') {
      if (!b.s)
        put(&b, '\0');
      if (b.failed) {
        free(b.s);
        fail(p, "Out of memory");
        return NULL;
      }
      return b.s;
    }
    if (c == '\\') {
      if (p->i == p->n)
        break;
      c = p->s[p->i++];
      if (c == '\r' || c == '\n') {
        if (p->i < p->n && ((c == '\r' && p->s[p->i] == '\n') ||
                            (c == '\n' && p->s[p->i] == '\r')))
          p->i++;
        continue;
      }
    } else if (c == '\r' || c == '\n') {
      if (p->i < p->n && ((c == '\r' && p->s[p->i] == '\n') ||
                          (c == '\n' && p->s[p->i] == '\r')))
        p->i++;
      c = '\n';
    }
    if (!c) {
      fail(p, "NUL in SGF value");
      break;
    }
    put(&b, c);
  }
  free(b.s);
  fail(p, "Unterminated property value");
  return NULL;
}
static sgf_node *tree(parser *p) {
  /* Explicit frames keep parsing safe on embedding servers' small stacks. */
  typedef struct {
    sgf_node *first, *last;
    int branched;
  } frame;
  size_t capacity = 129;
  frame *frames = calloc(capacity, sizeof(*frames));
  if (!frames) {
    fail(p, "Out of memory");
    return NULL;
  }
  size_t depth = 0;
  p->i++;
  space(p);
  while (p->i < p->n && !p->failed) {
    frame *f = &frames[depth];
    if (p->s[p->i] == ')') {
      if (!f->first) {
        fail(p, "Expected node after '('");
        break;
      }
      p->i++;
      if (!depth)
        break;
      depth--;
      space(p);
      continue;
    }
    if (p->s[p->i] == '(') {
      if (!f->first) {
        fail(p, "Expected node after '('");
        break;
      }
      if (depth == p->max_depth) {
        fail(p, "Variation nesting exceeds the configured limit");
        break;
      }
      if (depth + 1 == capacity) {
        const size_t grown = capacity * 2;
        frame *next = realloc(frames, grown * sizeof(*frames));
        if (!next) {
          fail(p, "Out of memory");
          break;
        }
        frames = next;
        capacity = grown;
        f = &frames[depth];
      }
      f->branched = 1;
      frames[depth + 1] = (frame){.last = f->last};
      depth++;
      p->i++;
      space(p);
      continue;
    }
    if (p->s[p->i] != ';' || f->branched) {
      fail(p, "Expected node, variation, or ')'");
      break;
    }
    if (++p->nodes > 100000) {
      fail(p, "Too many SGF nodes");
      break;
    }
    sgf_node *n = sgf_add_child(f->last);
    if (!n) {
      fail(p, "Out of memory");
      break;
    }
    if (!f->first)
      f->first = n;
    f->last = n;
    p->i++;
    space(p);
    while (p->i < p->n && p->s[p->i] >= 'A' && p->s[p->i] <= 'Z' &&
           !p->failed) {
      char name[64];
      size_t j = 0;
      while (p->i < p->n && p->s[p->i] >= 'A' && p->s[p->i] <= 'Z') {
        if (j + 1 >= sizeof(name)) {
          fail(p, "Property name too long");
          break;
        }
        name[j++] = p->s[p->i++];
      }
      name[j] = 0;
      space(p);
      if (p->i >= p->n || p->s[p->i] != '[') {
        fail(p, "Expected property value");
        break;
      }
      if (sgf_property_get(n, name)) {
        fail(p, "Duplicate property identifier");
        break;
      }
      do {
        char *v = value(p);
        if (!v)
          break;
        if (!sgf_append(n, name, v))
          fail(p, "Out of memory");
        free(v);
        space(p);
      } while (!p->failed && p->i < p->n && p->s[p->i] == '[');
    }
    space(p);
  }
  if (!p->failed && (depth || !p->i || p->s[p->i - 1] != ')'))
    fail(p, "Expected ')'");
  sgf_node *first = frames[0].first;
  free(frames);
  return first;
}
sgf_collection *sgf_parse_at_depth(const char *s, size_t length, size_t max_depth,
                                   sgf_error *error) {
  if (error)
    memset(error, 0, sizeof(*error));
  if (!s)
    return NULL;
  parser p = {.s = s, .n = length, .max_depth = max_depth, .err = error};
  sgf_collection *c = calloc(1, sizeof(*c));
  if (!c)
    return NULL;
  if (length >= 3 && !memcmp(s, "\xef\xbb\xbf", 3))
    p.i = 3;
  space(&p);
  sgf_node **tail = &c->trees;
  while (p.i < p.n && s[p.i] == '(' && !p.failed) {
    *tail = tree(&p);
    if (*tail)
      tail = &(*tail)->next;
    space(&p);
  }
  if (!p.failed && (p.i != p.n || !c->trees))
    fail(&p, "Expected SGF collection");
  if (p.failed) {
    sgf_free(c);
    return NULL;
  }
  return c;
}
sgf_collection *sgf_parse(const char *s, size_t length, sgf_error *error) {
  return sgf_parse_at_depth(s, length, 128, error);
}
char *sgf_serialize(const sgf_collection *c) {
  buffer b = {0};
  for (const sgf_node *root = c->trees; root; root = root->next) {
    const sgf_node *n = root;
    put(&b, '(');
    while (n) {
      put(&b, ';');
      for (const sgf_property *p = n->properties; p; p = p->next) {
        for (const char *s = p->name; *s; s++)
          put(&b, *s);
        for (size_t i = 0; i < p->count; i++) {
          put(&b, '[');
          for (const char *s = p->values[i]; *s; s++) {
            if (*s == ']' || *s == '\\')
              put(&b, '\\');
            put(&b, *s);
          }
          put(&b, ']');
        }
      }
      if (n->child) {
        if (n->child->next)
          put(&b, '(');
        n = n->child;
        continue;
      }
      while (n != root) {
        const sgf_node *parent = n->parent;
        if (parent->child->next) {
          put(&b, ')');
          if (n->next) {
            put(&b, '(');
            n = n->next;
            break;
          }
        }
        n = parent;
      }
      if (n == root)
        break;
    }
    put(&b, ')');
    put(&b, '\n');
  }
  if (b.failed) {
    free(b.s);
    return NULL;
  }
  if (!b.s) {
    put(&b, '\0');
  }
  return b.s;
}

void sgf_free_text(char *text) { free(text); }
