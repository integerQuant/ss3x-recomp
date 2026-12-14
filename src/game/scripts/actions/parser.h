#ifndef SSX3_NATIVE_ACTION_PARSER_H
#define SSX3_NATIVE_ACTION_PARSER_H
#include "scripts/actions/lexer.h"
#include "scripts/actions/nodes.h"
/* Owns the native expression-node arena for one source compiler. The source
 * text owner remains live until parsing and code generation have finished. */
struct ssx3_action_symbol { char name[64]; struct ssx3_action_node *expression; };
struct ssx3_action_parser {
 struct ssx3_action_lexer lexer;
 struct ssx3_action_nodes nodes;
 struct ssx3_action_symbol symbols[512];
 unsigned symbol_count;
 struct ssx3_action_symbol *current_symbol;
 int native_error;
};
void ssx3_action_parser_initialize(struct ssx3_action_parser *,const void *,size_t);
int ssx3_action_parse_program(struct ssx3_action_parser *);
struct ssx3_action_node *ssx3_action_parse_expression(struct ssx3_action_parser *);
/* Logical-or is the next lower-precedence source production. */
struct ssx3_action_node *ssx3_action_parse_logical_or(struct ssx3_action_parser *);
struct ssx3_action_node *ssx3_action_parse_logical_and(struct ssx3_action_parser *);
struct ssx3_action_node *ssx3_action_parse_comparison(struct ssx3_action_parser *);
struct ssx3_action_node *ssx3_action_parse_sum(struct ssx3_action_parser *);
struct ssx3_action_node *ssx3_action_parse_product(struct ssx3_action_parser *);
struct ssx3_action_node *ssx3_action_parse_primary(struct ssx3_action_parser *);
#endif
