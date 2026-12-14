#include "scripts/actions/nodes.h"
#include <string.h>

/* 2010A0 builds the 0x800-node free chain in ascending order. */
void ssx3_action_nodes_initialize(struct ssx3_action_nodes *owner)
{
 for(unsigned i=0;i<SSX3_ACTION_COMPILER_NODE_CAPACITY;i++)
  owner->nodes[i].value.next_free=i+1<SSX3_ACTION_COMPILER_NODE_CAPACITY?&owner->nodes[i+1]:0;
 owner->free=&owner->nodes[0];
}
/* 1FD430 pops the real compiler arena and clears the new expression node. */
struct ssx3_action_node *ssx3_action_node_allocate(struct ssx3_action_nodes *owner)
{
 struct ssx3_action_node *node=owner->free;
 if(!node)return 0;
 owner->free=node->value.next_free;memset(node,0,sizeof *node);return node;
}
/* Original 1FD450 returns children in source order before returning the
 * parent to the arena. The table is the authenticated 1FD4D0 kind mapping. */
void ssx3_action_node_release(struct ssx3_action_nodes *owner,struct ssx3_action_node *node)
{
 if(!node)return;
 static const unsigned char children[29]={
  3,2,2,2,2,2,2,2,2,2,2,2,2,1,1,2,2,0,0,1,1,1,1,1,1,1,1,1,1
 };
 unsigned count=node->kind>=5&&node->kind<=33?children[node->kind-5]:0;
 for(unsigned i=0;i<count;i++)ssx3_action_node_release(owner,node->value.child[i]);
 node->value.next_free=owner->free;owner->free=node;
}
