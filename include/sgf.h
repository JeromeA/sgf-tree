#ifndef LIBSGF_H
#define LIBSGF_H
#include <stddef.h>

/* A collection owns all its trees, properties and strings. Borrowed pointers
 * remain valid until their owner is edited or freed. Returned text is
 * free()able. */
typedef struct sgf_property {
  char *name;
  char **values;
  size_t count;
  struct sgf_property *next;
} sgf_property;
typedef struct sgf_node {
  struct sgf_node *parent, *child, *next;
  sgf_property *properties;
} sgf_node;
typedef struct {
  sgf_node *trees;
} sgf_collection;
typedef struct {
  size_t offset;
  char message[128];
} sgf_error;

sgf_collection *sgf_parse(const char *text, size_t length, sgf_error *error);
/* The default parser caps variation nesting at 128. */
sgf_collection *sgf_parse_at_depth(const char *text, size_t length, size_t max_depth, sgf_error *error);
char *sgf_serialize(const sgf_collection *collection);
void sgf_free_text(char *text);
void sgf_free(sgf_collection *collection);
sgf_node *sgf_add_child(sgf_node *parent);
const sgf_property *sgf_property_get(const sgf_node *node, const char *name);
const char *sgf_get(const sgf_node *node, const char *name);
int sgf_set(sgf_node *node, const char *name, const char *value);
int sgf_append(sgf_node *node, const char *name, const char *value);
void sgf_remove(sgf_node *node, const char *name);
#endif
