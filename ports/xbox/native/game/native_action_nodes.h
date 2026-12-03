#ifndef SSX3_NATIVE_ACTION_NODES_H
#define SSX3_NATIVE_ACTION_NODES_H
#include <stdint.h>
enum { SSX3_ACTION_COMPILER_NODE_CAPACITY = 2048 };
/* The source compiler's expression-node kinds are game-language values;
 * children and free-list links are genuine native pointers. */
struct ssx3_action_symbol;
struct ssx3_action_node {
 uint32_t kind;
 union {
  struct ssx3_action_node *child[3];
  struct ssx3_action_node *next_free;
  float constant;
  uint32_t symbol;
  struct { uint32_t index, property; } control;
  struct { struct ssx3_action_symbol *symbol; uint32_t property; } reference;
 } value;
};
struct ssx3_action_nodes {
 struct ssx3_action_node nodes[SSX3_ACTION_COMPILER_NODE_CAPACITY];
 struct ssx3_action_node *free;
};
void ssx3_action_nodes_initialize(struct ssx3_action_nodes *);
struct ssx3_action_node *ssx3_action_node_allocate(struct ssx3_action_nodes *);
void ssx3_action_node_release(struct ssx3_action_nodes *,struct ssx3_action_node *);
#endif
