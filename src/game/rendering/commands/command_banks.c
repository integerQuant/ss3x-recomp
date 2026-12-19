#include "gameplay/ui/overlay.h"
#include "rendering/fonts/glyph_producer.h"
#include "rendering/startup/graphics_owner.h"
#include <errno.h>
#include "scene/patches/model_asset.h"
#include "rendering/textures/texture_table.h"
#include "rendering/commands/command_banks.h"
#include "rendering/renderer/internal.h"
#include "frontend/scenes/scene_lifetime.h"
#include "rendering/renderer/grid_cache.h"
#include "scene/spatial/patch.h"
#include "scene/patches/tile_registry.h"
#include <stdlib.h>
#include <limits.h>
#include <string.h>


struct ssx3_command_texture_owner {
 struct ssx3_game_texture *textures[5];
 size_t references;
 int active,apply_captured;
};
static void command_texture_consume(struct ssx3_command_texture_owner *p)
{
 if(p&&p->active){
  for(unsigned i=0;i<5;i++){
   if(p->apply_captured)ssx3_renderer_texture_release_command(&p->textures[i]);
   else ssx3_renderer_texture_release_reader(&p->textures[i]);
  }
  p->active=0;
 }
}
static int command_texture_retain(struct ssx3_command_texture_owner *p)
{if(!p||p->references==SIZE_MAX)return 0;++p->references;return 1;}
static void command_texture_release(struct ssx3_command_texture_owner **slot)
{if(slot&&*slot){struct ssx3_command_texture_owner *p=*slot;*slot=NULL;if(!--p->references){command_texture_consume(p);free(p);}}}
struct ssx3_grid_reader {
 struct ssx3_renderer_grid_cache *cache;
 struct ssx3_renderer_grid_cache_entry *entry;
 struct ssx3_game_texture *textures[4];
 size_t references;
 int active;
};
static int grid_reader_retain(struct ssx3_grid_reader *p)
{if(!p||p->references==SIZE_MAX)return 0;++p->references;return 1;}
static void grid_reader_consume_textures(struct ssx3_grid_reader *p)
{if(p)for(unsigned i=0;i<4;i++)ssx3_renderer_texture_release_reader(&p->textures[i]);}
static void grid_reader_consume(struct ssx3_grid_reader *p)
{if(p&&p->active){grid_reader_consume_textures(p);ssx3_renderer_grid_cache_release_reader(p->cache,p->entry);p->active=0;}}
static void grid_reader_release(struct ssx3_grid_reader **slot)
{if(slot&&*slot){struct ssx3_grid_reader *p=*slot;*slot=NULL;if(!--p->references){grid_reader_consume(p);free(p);}}}
struct ssx3_patch_loan {
 struct ssx3_patch_loan *next;
 const struct ssx3_patch_tile_key *primary,*normal;
 int secondary;
};
struct ssx3_model_loan {struct ssx3_model_loan *next;struct ssx3_patch_model_asset *owner;struct ssx3_game_texture *textures[2];};
struct ssx3_patch_reader {struct ssx3_game_texture *textures[4];size_t references;int active;struct ssx3_patch_loan *loans;struct ssx3_model_loan *models;const struct ssx3_patch_command *last;};
static int patch_reader_retain(struct ssx3_patch_reader *p)
{if(!p||p->references==SIZE_MAX)return 0;++p->references;return 1;}
static void patch_reader_consume_model_textures(struct ssx3_patch_reader *p)
{if(p)for(struct ssx3_model_loan *m=p->models;m;m=m->next)
  for(unsigned i=0;i<2;i++)ssx3_renderer_texture_release_reader(&m->textures[i]);}
static void patch_reader_consume_models(struct ssx3_patch_reader *p)
{if(p)for(struct ssx3_model_loan *m=p->models;m;m=m->next)if(m->owner){
 --m->owner->queued_readers;m->owner=NULL;
}}
static void patch_reader_consume(struct ssx3_patch_reader *p)
{
 if(!p||!p->active)return;
 for(unsigned i=0;i<4;i++)ssx3_renderer_texture_release_reader(&p->textures[i]);
 for(struct ssx3_patch_loan *loan=p->loans;loan;loan=loan->next){
  ssx3_patch_tile_release_reader(loan->primary,0);
  ssx3_patch_tile_release_reader(loan->normal,loan->secondary);
 }
 p->active=0;
}
static void patch_reader_release(struct ssx3_patch_reader **slot)
{
 if(!slot||!*slot)return;struct ssx3_patch_reader *p=*slot;*slot=NULL;
 if(!--p->references){patch_reader_consume(p);patch_reader_consume_model_textures(p);patch_reader_consume_models(p);while(p->models){struct ssx3_model_loan *n=p->models->next;free(p->models);p->models=n;}while(p->loans){struct ssx3_patch_loan *n=p->loans->next;free(p->loans);p->loans=n;}free(p);}
}
static int patch_reader_add(struct ssx3_patch_reader *p,struct ssx3_renderer *r,const struct ssx3_patch_command *command)
{
 if(!p||!p->active||!r||!command||!command->group||!command->group->strips||
    command->part>=command->group->admitted_count)return 0;
 const struct ssx3_patch_strip *strip=command->group->strips[command->part];
 if(!strip||strip->binding<0||(size_t)strip->binding>=command->binding_count||
    (command->binding_captured ? command->captured_index!=strip->binding :
     (!command->bindings||!command->bindings[strip->binding])))return 0;
 struct ssx3_model_loan *model=calloc(1,sizeof *model);if(!model)return 0;
 const struct ssx3_patch_binding *binding=command->binding_captured?&command->captured_binding:command->bindings[strip->binding];
 for(unsigned i=0;i<2;i++)if(!ssx3_renderer_texture_retain_reader(r,binding->texture[i],&model->textures[i])){
  for(unsigned j=0;j<2;j++)ssx3_renderer_texture_release_reader(&model->textures[j]);
  free(model);return 0;
 }
 if(command->model_owner){
  if(command->model_owner->queued_readers==SIZE_MAX){
   for(unsigned i=0;i<2;i++)ssx3_renderer_texture_release_reader(&model->textures[i]);
   free(model);return 0;
  }
  model->owner=command->model_owner;++model->owner->queued_readers;
 }
 model->next=p->models;p->models=model;
 /* 1CC140 switches streams only when a logical key changes; a variant-only
  * change keeps the previous stream selection. */
 if(p->last&&p->last->tile==command->tile&&
    p->last->secondary_tile==command->secondary_tile)return 1;
 struct ssx3_patch_loan *loan=malloc(sizeof *loan);if(!loan)return 0;
 loan->primary=command->tile;loan->secondary=command->variant>=0;
 loan->normal=loan->secondary?command->secondary_tile:command->tile;
 if(!ssx3_patch_tile_hold_reader(loan->primary,0)){free(loan);return 0;}
 if(!ssx3_patch_tile_hold_reader(loan->normal,loan->secondary)){
  ssx3_patch_tile_release_reader(loan->primary,0);free(loan);return 0;
 }
 loan->next=p->loans;p->loans=loan;return 1;
}

struct ssx3_owned_mesh_command {struct ssx3_command *command;void (*destroy)(struct ssx3_command *);size_t refs;};
static int owned_mesh_retain(struct ssx3_owned_mesh_command *o)
{if(!o||o->refs==SIZE_MAX)return 0;++o->refs;return 1;}
static void owned_mesh_release(struct ssx3_owned_mesh_command **slot)
{if(!slot||!*slot)return;struct ssx3_owned_mesh_command *o=*slot;*slot=NULL;if(!--o->refs){o->destroy(o->command);free(o);}}
struct ssx3_command_record {
 struct ssx3_command *command;
 struct ssx3_renderer *renderer;
 struct ssx3_render_state state;
 struct ssx3_command_record *left, *right, *parent, *equal_next;
 struct ssx3_command_record *peer;
 struct ssx3_menu_scene_lifetime *mesh_lifetime;
 struct ssx3_owned_mesh_command *owned_mesh;
 struct ssx3_grid_reader *grid_owner;
 struct ssx3_patch_reader *patch_owner;
 struct ssx3_command_texture_owner *texture_owner;
 uint64_t texture_sequence,texture_protected_sequence;
 uint64_t loan_sequence,protected_sequence;
 uint64_t grid_sequence,grid_protected_sequence;
 uint64_t patch_sequence,patch_protected_sequence;
 unsigned char allocation_bank;
 unsigned char bank;
 unsigned char balance, flag23, view_index;
 enum ssx3_render_layer layer;
 unsigned order_group;
};

struct ssx3_mesh_retirement_entry {
 struct ssx3_command_record *record;
 struct ssx3_menu_scene_lifetime *owner;
 struct ssx3_owned_mesh_command *owned_mesh;
 uint64_t sequence;
 struct ssx3_grid_reader *grid;
 uint64_t grid_sequence;
 struct ssx3_patch_reader *patch;
 uint64_t patch_sequence;
 struct ssx3_command_texture_owner *texture;
 uint64_t texture_sequence;
};
struct ssx3_mesh_root_owner {size_t refs;unsigned retired,operations;};
static int root_retain(struct ssx3_mesh_root_owner *o){if(!o||o->refs==SIZE_MAX)return 0;++o->refs;return 1;}
static int root_operation_retain(struct ssx3_mesh_root_owner *o)
{if(!o||o->operations==UINT_MAX||!root_retain(o))return 0;++o->operations;return 1;}
static void root_release(struct ssx3_mesh_root_owner **slot){if(!slot||!*slot)return;struct ssx3_mesh_root_owner *o=*slot;*slot=NULL;if(!--o->refs)free(o);}
struct ssx3_mesh_retirement_batch {
 struct ssx3_mesh_retirement_batch *next;
 size_t count;
 unsigned bank,discarded;
 struct ssx3_mesh_root_owner *root;
 struct ssx3_mesh_retirement_entry entries[];
};
static void reap_discarded(struct ssx3_command_banks *b)
{
 if(b->traversal_depth)return;
 struct ssx3_mesh_retirement_batch **link=&b->retirements;
 while(*link) {
  struct ssx3_mesh_retirement_batch *batch=*link;
  if(!batch->discarded){link=&batch->next;continue;}
  for(size_t i=0;i<batch->count;i++) {
   struct ssx3_mesh_retirement_entry *e=&batch->entries[i];
   if(e->record->mesh_lifetime==e->owner && e->record->loan_sequence==e->sequence)
    ssx3_menu_scene_lifetime_release(&e->record->mesh_lifetime);
   ssx3_menu_scene_lifetime_release(&e->owner);
   if(e->record->owned_mesh==e->owned_mesh && e->record->loan_sequence==e->sequence)owned_mesh_release(&e->record->owned_mesh);
   owned_mesh_release(&e->owned_mesh);
   if(e->grid){
    if(e->record->grid_owner==e->grid&&e->record->grid_sequence==e->grid_sequence)
     grid_reader_release(&e->record->grid_owner);
    grid_reader_release(&e->grid);
   }
   if(e->texture){
    if(e->record->texture_owner==e->texture&&e->record->texture_sequence==e->texture_sequence)command_texture_release(&e->record->texture_owner);
    command_texture_release(&e->texture);
   }
   if(e->patch){
    if(e->record->patch_owner==e->patch&&e->record->patch_sequence==e->patch_sequence)
     patch_reader_release(&e->record->patch_owner);
    patch_reader_release(&e->patch);
   }
  }
  *link=batch->next;root_release(&batch->root);free(batch);
 }
}

int ssx3_command_banks_init(struct ssx3_command_banks *b,struct ssx3_command_sort_context *context)
{
 if (!b || !context || b->bank[0].records || b->bank[1].records) return 0;
 struct ssx3_command_banks made = {.sort_context=context};
 made.bank[0].records=calloc(2u*SSX3_RENDER_COMMAND_CAPACITY,sizeof *made.bank[0].records);
 if (!made.bank[0].records) return 0;
 made.bank[1].records=made.bank[0].records+SSX3_RENDER_COMMAND_CAPACITY;
 for (unsigned i=0;i<2;++i)
  for (size_t j=0;j<SSX3_RENDER_COMMAND_CAPACITY;++j) {
   made.bank[i].records[j].bank=(unsigned char)i;
   made.bank[i].records[j].peer=&made.bank[1u-i].records[j];
   for (unsigned k=0;k<4;k++) made.bank[i].records[j].state.texture_id[k]=-1;
  }
 *b = made;
 return 1;
}
int ssx3_command_banks_destroy(struct ssx3_command_banks *b)
{
 if(!b || b->traversal_depth||b->root_operations)return 0;
 for(unsigned i=0;i<2;i++)if(b->bank[i].root_owner&&b->bank[i].root_owner->operations)return 0;
 for(struct ssx3_mesh_retirement_batch *p=b->retirements;p;p=p->next)if(p->root&&p->root->operations)return 0;
 if(b->bank[0].records) {
  /* No active traversal remains. Discard roots and release every outstanding
   * slot loan, including a slot belonging to an overlapping physical pool. */
  ssx3_command_bank_discard_mesh_root(b,0);
  ssx3_command_bank_discard_mesh_root(b,1);
  for(size_t i=0;i<2u*SSX3_RENDER_COMMAND_CAPACITY;i++)
   {ssx3_menu_scene_lifetime_release(&b->bank[0].records[i].mesh_lifetime);
    grid_reader_release(&b->bank[0].records[i].grid_owner);patch_reader_release(&b->bank[0].records[i].patch_owner);owned_mesh_release(&b->bank[0].records[i].owned_mesh);command_texture_release(&b->bank[0].records[i].texture_owner);}
 }
 for(unsigned i=0;i<2;i++)root_release(&b->bank[i].root_owner);
 free(b->bank[0].records);memset(b,0,sizeof *b);return 1;
}
int ssx3_command_banks_abandon(struct ssx3_command_banks *b)
{
 if(!b||b->traversal_depth||b->root_operations)return 0;
 for(unsigned i=0;i<2;i++)if(b->bank[i].root_owner&&b->bank[i].root_owner->operations)return 0;
 for(struct ssx3_mesh_retirement_batch *p=b->retirements;p;p=p->next)if(p->root&&p->root->operations)return 0;
 if(b->bank[0].records){
  ssx3_command_bank_discard_mesh_root(b,0);
  ssx3_command_bank_discard_mesh_root(b,1);
  for(size_t i=0;i<2u*SSX3_RENDER_COMMAND_CAPACITY;i++)
   {ssx3_menu_scene_lifetime_release(&b->bank[0].records[i].mesh_lifetime);
    grid_reader_release(&b->bank[0].records[i].grid_owner);patch_reader_release(&b->bank[0].records[i].patch_owner);owned_mesh_release(&b->bank[0].records[i].owned_mesh);command_texture_release(&b->bank[0].records[i].texture_owner);}
 }
 for(unsigned i=0;i<2;i++){b->bank[i].used=0;b->bank[i].root=NULL;root_release(&b->bank[i].root_owner);}
 b->cursor=NULL;b->active_root=NULL;
 if(b->sort_context)b->sort_context->last_inserted=NULL;
 return 1;
}
struct ssx3_command_record *ssx3_command_bank_reserve(struct ssx3_renderer *renderer,struct ssx3_command_banks *b,
                             const struct ssx3_render_state *state)
{
 /* 1CDCF0 uses frame-bank end pointers, not traversal selection. Copy before
  * snapshot; callbacks can alter a bank end or frame while it is running. */
 unsigned bank=(unsigned)(renderer->frame_number%2);
 enum ssx3_render_layer layer=renderer->command_layer;
 if (bank>1 || !b->bank[bank].records ||
     b->bank[bank].used>=(2u-bank)*SSX3_RENDER_COMMAND_CAPACITY) return 0;
 b->bank[bank].records[b->bank[bank].used].state=*state;
 unsigned snapshot_bank=(unsigned)(renderer->frame_number%2);
 if (snapshot_bank>1) return 0;
 unsigned slot=ssx3_renderer_select_state_snapshot(renderer);
 if (ssx3_renderer_has_error(renderer)) return 0;
 struct ssx3_command_bank *snapshot_end=&b->bank[snapshot_bank];
 if (snapshot_end->used>=(2u-snapshot_bank)*SSX3_RENDER_COMMAND_CAPACITY) return 0;
 struct ssx3_render_state *target=&snapshot_end->records[snapshot_end->used].state;
 target->sort_mode=(target->sort_mode&~31u)|(slot&31u);
 bank=(unsigned)(renderer->frame_number%2);
 if (bank>1 || b->bank[bank].used>=(2u-bank)*SSX3_RENDER_COMMAND_CAPACITY) return 0;
 struct ssx3_command_record *record=&b->bank[bank].records[b->bank[bank].used++];
 /* A physical peer slot cannot be overwritten while a real native backing
  * is still owned by the other active bank. */
 if(record->mesh_lifetime) {
  if(record->protected_sequence!=record->loan_sequence){ssx3_renderer_native_fail(renderer);return NULL;}
  ssx3_menu_scene_lifetime_release(&record->mesh_lifetime);
 }
 if(record->owned_mesh){
  if(record->protected_sequence!=record->loan_sequence){ssx3_renderer_native_fail(renderer);return NULL;}
  owned_mesh_release(&record->owned_mesh);
 }
 if(record->grid_owner){
  if(record->grid_owner->active&&record->grid_protected_sequence!=record->grid_sequence){ssx3_renderer_native_fail(renderer);return NULL;}
  grid_reader_release(&record->grid_owner);
 }
 if(record->texture_owner){
  if(record->texture_owner->active&&record->texture_protected_sequence!=record->texture_sequence){ssx3_renderer_native_fail(renderer);return NULL;}
  command_texture_release(&record->texture_owner);
 }
 if(record->patch_owner){
  if(record->patch_owner->active&&record->patch_protected_sequence!=record->patch_sequence){ssx3_renderer_native_fail(renderer);return NULL;}
  patch_reader_release(&record->patch_owner);
 }
 record->command=NULL;
 record->layer=layer;record->order_group=0;
 record->allocation_bank=(unsigned char)bank;record->view_index=(unsigned char)renderer->current_view;record->renderer=renderer;
 return record;
}
void ssx3_command_record_attach(struct ssx3_command_record *r,struct ssx3_command *cmd)
{ r->command=cmd; }
int ssx3_command_record_attach_live_textures(struct ssx3_command_record *r,struct ssx3_command *cmd)
{
 if(!r||!cmd||!cmd->ops||!cmd->ops->execute||r->texture_owner)return 0;
 int needed=0;for(unsigned i=0;i<4;i++)if(r->state.texture_id[i]>=0)needed=1;
 if(!needed){ssx3_command_record_attach(r,cmd);return 1;}
 if(r->texture_sequence==UINT64_MAX)return 0;
 struct ssx3_command_texture_owner *owner=calloc(1,sizeof *owner);if(!owner)return 0;
 owner->references=1;owner->active=1;
 /* Live selectors require their table entries through state application and
  * execute. Captured-image commands can instead survive a detached entry. */
 for(unsigned i=0;i<4;i++)if(!ssx3_renderer_texture_retain_reader(r->renderer,r->state.texture_id[i],&owner->textures[i])){
  command_texture_release(&owner);return 0;
 }
 ++r->texture_sequence;r->texture_owner=owner;ssx3_command_record_attach(r,cmd);return 1;
}
int ssx3_command_record_attach_mesh(struct ssx3_command_record *r,struct ssx3_command *cmd,
                                    struct ssx3_menu_scene_lifetime *owner)
{
 if(!r||!cmd||!cmd->ops||!cmd->ops->execute||!owner||r->mesh_lifetime||
    r->loan_sequence==UINT64_MAX||!ssx3_menu_scene_lifetime_retain_existing(owner))return 0;
 ++r->loan_sequence;r->mesh_lifetime=owner;r->command=cmd;return 1;
}
int ssx3_command_record_attach_owned(struct ssx3_command_record *r,struct ssx3_command *cmd,
 void (*destroy)(struct ssx3_command *))
{
 if(!r||!cmd||!cmd->ops||!cmd->ops->execute||!destroy||r->owned_mesh||
    r->mesh_lifetime||r->grid_owner||r->patch_owner||r->texture_owner||r->loan_sequence==UINT64_MAX)return 0;
 struct ssx3_owned_mesh_command *held=malloc(sizeof *held);if(!held)return 0;
 *held=(struct ssx3_owned_mesh_command){cmd,destroy,1};
 if(!ssx3_command_record_attach_live_textures(r,cmd)){free(held);return 0;}
 ++r->loan_sequence;r->owned_mesh=held;return 1;
}
int ssx3_command_record_attach_owned_mesh(struct ssx3_command_record *r,struct ssx3_command *cmd,
 struct ssx3_menu_scene_lifetime *owner,void (*destroy)(struct ssx3_command *))
{
 if(!r||r->owned_mesh||!destroy)return 0;
 struct ssx3_owned_mesh_command *held=malloc(sizeof *held);if(!held)return 0;
 *held=(struct ssx3_owned_mesh_command){cmd,destroy,1};
 if(!ssx3_command_record_attach_mesh(r,cmd,owner)){free(held);return 0;}
 r->owned_mesh=held;return 1;
}
int ssx3_command_record_attach_grid(struct ssx3_command_record *r,struct ssx3_command *cmd,
 struct ssx3_renderer_grid_cache *owner,struct ssx3_renderer_grid_cache_entry *entry)
{
 if(!r||!cmd||!cmd->ops||!cmd->ops->execute||!owner||r->grid_owner||r->grid_sequence==UINT64_MAX)return 0;
 struct ssx3_grid_reader *reader=malloc(sizeof *reader);if(!reader)return 0;
 if(!ssx3_renderer_grid_cache_retain_reader(owner,entry)){free(reader);return 0;}
 *reader=(struct ssx3_grid_reader){.cache=owner,.entry=entry,.references=1,.active=1};
 for(unsigned i=0;i<4;i++)if(!ssx3_renderer_texture_retain_reader(r->renderer,r->state.texture_id[i],&reader->textures[i])){
  grid_reader_release(&reader);return 0;
 }
 ++r->grid_sequence;r->grid_owner=reader;r->command=cmd;return 1;
}
int ssx3_command_record_attach_patch(struct ssx3_command_record *r,struct ssx3_patch_command *command,uint64_t *sequence)
{
 if(!r||!command||!sequence||!command->base.ops||!command->base.ops->execute||
    r->patch_owner||r->patch_sequence==UINT64_MAX)return 0;
 struct ssx3_patch_reader *reader=calloc(1,sizeof *reader);if(!reader)return 0;
 reader->references=1;reader->active=1;
 for(unsigned i=0;i<4;i++)if(!ssx3_renderer_texture_retain_reader(r->renderer,r->state.texture_id[i],&reader->textures[i])){
  patch_reader_release(&reader);return 0;
 }
 if(!patch_reader_add(reader,r->renderer,command)){patch_reader_release(&reader);return 0;}
 reader->last=command;++r->patch_sequence;r->patch_owner=reader;r->command=&command->base;*sequence=r->patch_sequence;return 1;
}
int ssx3_command_record_append_patch(struct ssx3_command_record *r,struct ssx3_patch_command *command,
                                     const struct ssx3_patch_command *previous,uint64_t sequence)
{
 if(!r||!r->patch_owner||r->patch_sequence!=sequence||r->patch_owner->last!=previous||!patch_reader_add(r->patch_owner,r->renderer,command))return 0;
 r->patch_owner->last=command;return 1;
}
int ssx3_command_bank_preserve_root(struct ssx3_command_banks *b,unsigned index,struct ssx3_mesh_root_owner **out)
{
 if(out)*out=NULL;
 if(!b||index>1||!b->bank[index].records)return 0;
 struct ssx3_mesh_root_owner *root=b->bank[index].root_owner;
 if(!root&&(b->bank[index].root||b->bank[index].used)){root=calloc(1,sizeof *root);if(!root)return 0;root->refs=1;b->bank[index].root_owner=root;}
 size_t count=0;
 for(size_t i=0;i<b->bank[index].used;i++) {
  struct ssx3_command_record *r=&b->bank[index].records[i];
  if((r->mesh_lifetime||r->owned_mesh||r->grid_owner||r->patch_owner||r->texture_owner) && r->allocation_bank==index)++count;
 }
 if(!count){if(out&&root){if(b->root_operations==UINT_MAX||!root_operation_retain(root))return 0;++b->root_operations;*out=root;}return 1;}
 if(!root||!root_retain(root))return 0;
 if(count>(SIZE_MAX-sizeof(struct ssx3_mesh_retirement_batch))/sizeof(struct ssx3_mesh_retirement_entry)){root_release(&root);return 0;}
 struct ssx3_mesh_retirement_batch *batch=malloc(sizeof *batch+count*sizeof batch->entries[0]);
 if(!batch){root_release(&root);return 0;}
 batch->next=NULL;batch->count=0;batch->bank=index;batch->discarded=0;batch->root=root;
 for(size_t i=0;i<b->bank[index].used;i++) {
  struct ssx3_command_record *r=&b->bank[index].records[i];
  if((!r->mesh_lifetime&&!r->owned_mesh&&!r->grid_owner&&!r->patch_owner&&!r->texture_owner)||r->allocation_bank!=index)continue;
  if(r->mesh_lifetime&&!ssx3_menu_scene_lifetime_retain_existing(r->mesh_lifetime)) {
   while(batch->count){struct ssx3_mesh_retirement_entry *e=&batch->entries[--batch->count];ssx3_menu_scene_lifetime_release(&e->owner);owned_mesh_release(&e->owned_mesh);grid_reader_release(&e->grid);patch_reader_release(&e->patch);command_texture_release(&e->texture);}
   root_release(&batch->root);free(batch);return 0;
  }
  if(r->grid_owner&&!grid_reader_retain(r->grid_owner)){
   struct ssx3_menu_scene_lifetime *owner=r->mesh_lifetime;ssx3_menu_scene_lifetime_release(&owner);
   while(batch->count){struct ssx3_mesh_retirement_entry *e=&batch->entries[--batch->count];ssx3_menu_scene_lifetime_release(&e->owner);owned_mesh_release(&e->owned_mesh);grid_reader_release(&e->grid);patch_reader_release(&e->patch);command_texture_release(&e->texture);}
   root_release(&batch->root);free(batch);return 0;
  }
  if(r->patch_owner&&!patch_reader_retain(r->patch_owner)){
   struct ssx3_menu_scene_lifetime *owner=r->mesh_lifetime;ssx3_menu_scene_lifetime_release(&owner);
   struct ssx3_grid_reader *grid=r->grid_owner;grid_reader_release(&grid);
   while(batch->count){struct ssx3_mesh_retirement_entry *e=&batch->entries[--batch->count];ssx3_menu_scene_lifetime_release(&e->owner);owned_mesh_release(&e->owned_mesh);grid_reader_release(&e->grid);patch_reader_release(&e->patch);command_texture_release(&e->texture);}
   root_release(&batch->root);free(batch);return 0;
  }
  if(r->owned_mesh&&!owned_mesh_retain(r->owned_mesh)){
   struct ssx3_menu_scene_lifetime *owner=r->mesh_lifetime;ssx3_menu_scene_lifetime_release(&owner);
   struct ssx3_grid_reader *grid=r->grid_owner;grid_reader_release(&grid);
   struct ssx3_patch_reader *patch=r->patch_owner;patch_reader_release(&patch);
   while(batch->count){struct ssx3_mesh_retirement_entry *e=&batch->entries[--batch->count];ssx3_menu_scene_lifetime_release(&e->owner);owned_mesh_release(&e->owned_mesh);grid_reader_release(&e->grid);patch_reader_release(&e->patch);command_texture_release(&e->texture);}
   root_release(&batch->root);free(batch);return 0;
  }
  if(r->texture_owner&&!command_texture_retain(r->texture_owner)){
   struct ssx3_menu_scene_lifetime *owner=r->mesh_lifetime;ssx3_menu_scene_lifetime_release(&owner);
   struct ssx3_grid_reader *grid=r->grid_owner;grid_reader_release(&grid);
   struct ssx3_patch_reader *patch=r->patch_owner;patch_reader_release(&patch);
   struct ssx3_owned_mesh_command *mesh=r->owned_mesh;owned_mesh_release(&mesh);
   while(batch->count){struct ssx3_mesh_retirement_entry *e=&batch->entries[--batch->count];ssx3_menu_scene_lifetime_release(&e->owner);owned_mesh_release(&e->owned_mesh);grid_reader_release(&e->grid);patch_reader_release(&e->patch);command_texture_release(&e->texture);}
   root_release(&batch->root);free(batch);return 0;
  }
  batch->entries[batch->count++]=(struct ssx3_mesh_retirement_entry){r,r->mesh_lifetime,r->owned_mesh,r->loan_sequence,r->grid_owner,r->grid_sequence,r->patch_owner,r->patch_sequence,r->texture_owner,r->texture_sequence};
 }
 for(size_t i=0;i<batch->count;i++){
  batch->entries[i].record->protected_sequence=batch->entries[i].sequence;
  batch->entries[i].record->grid_protected_sequence=batch->entries[i].grid_sequence;
  batch->entries[i].record->patch_protected_sequence=batch->entries[i].patch_sequence;
  batch->entries[i].record->texture_protected_sequence=batch->entries[i].texture_sequence;
 }
 batch->next=b->retirements;b->retirements=batch;
 if(out){if(b->root_operations==UINT_MAX||!root_operation_retain(root))return 0;++b->root_operations;*out=root;}return 1;
}
int ssx3_command_bank_preserve_mesh_readers(struct ssx3_command_banks *b,unsigned index)
{return ssx3_command_bank_preserve_root(b,index,NULL);}
void ssx3_command_bank_discard_preserved(struct ssx3_command_banks *b,struct ssx3_mesh_root_owner *root)
{
 if(!b||!root)return;root->retired=1;
 for(struct ssx3_mesh_retirement_batch *p=b->retirements;p;p=p->next)if(p->root==root)p->discarded=1;
 for(unsigned i=0;i<2;i++)if(b->bank[i].root_owner==root)root_release(&b->bank[i].root_owner);
 if(root->operations){--root->operations;--b->root_operations;}root_release(&root);reap_discarded(b);
}
void ssx3_command_bank_release_preserved(struct ssx3_command_banks *b,struct ssx3_mesh_root_owner *root)
{if(b&&root&&root->operations){--root->operations;--b->root_operations;}root_release(&root);}
void ssx3_command_bank_discard_mesh_root(struct ssx3_command_banks *b,unsigned index)
{
 if(!b||index>1)return;
 struct ssx3_mesh_root_owner *root=b->bank[index].root_owner;
 if(root)root->retired=1;
 for(struct ssx3_mesh_retirement_batch *p=b->retirements;p;p=p->next)
  if(p->bank==index&&(!p->root||p->root==root||p->root->retired))p->discarded=1;
 root_release(&b->bank[index].root_owner);
 reap_discarded(b);
}
void ssx3_command_record_set_mode(struct ssx3_command_record *r,uint32_t mode)
{ r->state.sort_mode=(r->state.sort_mode&~31u)|(mode&31u); }
struct ssx3_render_state *ssx3_command_record_state(struct ssx3_command_record *r)
{ return &r->state; }
static struct ssx3_command_record *submit_target(struct ssx3_renderer *renderer,struct ssx3_command_banks *b,
 struct ssx3_command *cmd,const struct ssx3_render_state *state,int32_t target,struct ssx3_game_texture **captured)
{
 if(!cmd||!cmd->ops||!cmd->ops->execute)return NULL;
 if(captured)*captured=NULL;
 struct ssx3_command_record *r=ssx3_command_bank_reserve(renderer,b,state);
 if(!r)return NULL;
 int needs_texture=target>=0;for(unsigned i=0;i<4;i++)if(r->state.texture_id[i]>=0)needs_texture=1;
 if(!needs_texture){ssx3_command_record_attach(r,cmd);return r;}
 if(r->texture_sequence==UINT64_MAX){ssx3_renderer_native_fail(renderer);return NULL;}
 struct ssx3_command_texture_owner *owner=calloc(1,sizeof *owner);
 if(!owner){ssx3_renderer_native_fail(renderer);return NULL;}
 owner->references=1;owner->active=1;owner->apply_captured=1;
 for(unsigned i=0;i<4;i++)if(!ssx3_renderer_texture_capture_command(renderer,r->state.texture_id[i],&owner->textures[i])){
  command_texture_release(&owner);ssx3_renderer_native_fail(renderer);return NULL;}
 if(target>=0&&(!ssx3_renderer_texture_capture_command(renderer,target,&owner->textures[4])||!owner->textures[4])){
  command_texture_release(&owner);ssx3_renderer_native_fail(renderer);return NULL;}
 if(captured)*captured=owner->textures[4];
 ++r->texture_sequence;r->texture_owner=owner;ssx3_command_record_attach(r,cmd);return r;
}
struct ssx3_command_record *ssx3_command_bank_submit(struct ssx3_renderer *renderer,struct ssx3_command_banks *b,
 struct ssx3_command *cmd,const struct ssx3_render_state *state)
{return submit_target(renderer,b,cmd,state,-1,NULL);}
struct ssx3_command_record *ssx3_command_bank_submit_target(struct ssx3_renderer *renderer,struct ssx3_command_banks *b,
 struct ssx3_command *cmd,const struct ssx3_render_state *state,int32_t target,struct ssx3_game_texture **captured)
{return submit_target(renderer,b,cmd,state,target,captured);}
/* Seven-state insertion is defined below; source and actor review remain
 * required before this private native conversion is connected. */
static struct ssx3_command_record *active_link(struct ssx3_command_banks *,struct ssx3_command_record *);
static void ssx3_command_bank_insert_original(struct ssx3_renderer *,struct ssx3_command_banks *,struct ssx3_command_record *);
void ssx3_command_bank_sort(struct ssx3_renderer *renderer,struct ssx3_command_banks *b)
{
 unsigned frame=(unsigned)(renderer->frame_number%2);
 if (frame>1) {ssx3_renderer_native_fail(renderer);return;}
 size_t position=(size_t)frame*SSX3_RENDER_COMMAND_CAPACITY;
 size_t end=(size_t)frame*SSX3_RENDER_COMMAND_CAPACITY+b->bank[frame].used;
 if(end>2u*SSX3_RENDER_COMMAND_CAPACITY){ssx3_renderer_native_fail(renderer);return;}
 unsigned layered=0;
 for(size_t i=position;i<end;i++)if(b->bank[0].records[i].layer==SSX3_RENDER_LAYER_POSTPROCESS)layered=1;
 for(size_t i=position;i<end;i++){
  struct ssx3_command_record *record=&b->bank[0].records[i];
  record->order_group=ssx3_command_order_group(layered,record->layer,&record->state);
 }
 while (position<end) {
  if (position>=2u*SSX3_RENDER_COMMAND_CAPACITY) {ssx3_renderer_native_fail(renderer);return;}
  struct ssx3_command_record *r=&b->bank[0].records[position++];
  ssx3_command_bank_insert_original(renderer,b,r);
  if (ssx3_renderer_has_error(renderer)) return;
  frame=(unsigned)(renderer->frame_number%2);
  if (frame>1) {ssx3_renderer_native_fail(renderer);return;}
  end=(size_t)frame*SSX3_RENDER_COMMAND_CAPACITY+b->bank[frame].used;
 }
 frame=(unsigned)(renderer->frame_number%2);
 if (frame>1) {ssx3_renderer_native_fail(renderer);return;}
 b->cursor=active_link(b,b->bank[frame].root);
 if (b->bank[frame].used)
  while (b->cursor && b->cursor->left) b->cursor=active_link(b,b->cursor->left);
}
/* Each record owns a direct peer reference in the other native pool. Source
 * link selection after a bank switch chooses that paired object directly. */
static struct ssx3_command_record *active_link(struct ssx3_command_banks *b,
                                               struct ssx3_command_record *link)
{
 return link && link->bank!=b->selected ? link->peer : link;
}
static int same_record(const struct ssx3_command_record *a,const struct ssx3_command_record *b)
{ return a && b && (a==b || a->peer==b); }
static struct ssx3_command_record *link_in_bank(struct ssx3_command_record *link,unsigned bank)
{ return link && link->bank!=bank ? link->peer : link; }
static struct ssx3_command_record *successor(struct ssx3_command_banks *b,
                                              struct ssx3_command_record *p)
{
 /* 1C0F70 captures the active pool once for the right-subtree descent and
  * first parent; only later parent ascents reload the active pool. */
 unsigned initial_bank=b->selected;
 struct ssx3_command_record *node=link_in_bank(p->right,initial_bank);
 if (node) { while (node->left) node=link_in_bank(node->left,initial_bank); return node; }
 struct ssx3_command_record *child=p;
 node=link_in_bank(p->parent,initial_bank);
 while (node) {
  if (same_record(node->left,child)) return node;
  child=node; node=active_link(b,node->parent);
 }
 return NULL;
}
void ssx3_command_bank_execute_before(struct ssx3_command_banks *b,
                                      struct ssx3_renderer *renderer,int threshold)
{
 unsigned frame=(unsigned)(renderer->frame_number%2);
 if (frame>1) {ssx3_renderer_native_fail(renderer);return;}
 if (!b->bank[frame].used) return;
 if(b->traversal_depth==UINT_MAX){ssx3_renderer_native_fail(renderer);return;}
 ++b->traversal_depth;
 while (!ssx3_renderer_has_error(renderer) && b->cursor &&
        (int)(b->cursor->state.sort_mode >> 26) < threshold) {
  struct ssx3_command_record *q=b->cursor;
  do {
   struct ssx3_command_texture_owner *texture=q->texture_owner;
   uint64_t texture_sequence=q->texture_sequence;
   if(texture&&(!texture->active||!command_texture_retain(texture))){ssx3_renderer_native_fail(renderer);goto done;}
   struct ssx3_grid_reader *grid=q->grid_owner;
   uint64_t grid_sequence=q->grid_sequence;
   struct ssx3_patch_reader *patch=q->patch_owner;
   uint64_t patch_sequence=q->patch_sequence;
   struct ssx3_command *command=q->command;
   struct ssx3_owned_mesh_command *owned=q->owned_mesh;
   if(owned&&!owned_mesh_retain(owned)){ssx3_renderer_native_fail(renderer);command_texture_release(&texture);goto done;}
   if(grid&&!grid->active){owned_mesh_release(&owned);ssx3_renderer_native_fail(renderer);command_texture_release(&texture);goto done;}
   if(grid&&!grid_reader_retain(grid)){owned_mesh_release(&owned);ssx3_renderer_native_fail(renderer);command_texture_release(&texture);goto done;}
   if(patch&&(!patch->active||!patch_reader_retain(patch))){ssx3_renderer_native_fail(renderer);grid_reader_release(&grid);owned_mesh_release(&owned);command_texture_release(&texture);goto done;}
   /* State application is already part of the actual command consumer and
    * may reenter Source. Its live tile changes must remain observable. */
   if(texture&&texture->apply_captured)ssx3_renderer_apply_state_captured(renderer,&q->state,texture->textures);
   else ssx3_renderer_apply_state(renderer,&q->state);
   if (ssx3_renderer_has_error(renderer)){grid_reader_release(&grid);patch_reader_release(&patch);owned_mesh_release(&owned);command_texture_release(&texture);goto done;}
   if(texture&&(q->texture_owner!=texture||q->texture_sequence!=texture_sequence||q->command!=command)){ssx3_renderer_native_fail(renderer);grid_reader_release(&grid);patch_reader_release(&patch);owned_mesh_release(&owned);command_texture_release(&texture);goto done;}
   if(grid&&(q->grid_owner!=grid||q->grid_sequence!=grid_sequence||q->command!=command)){
    ssx3_renderer_native_fail(renderer);grid_reader_release(&grid);patch_reader_release(&patch);owned_mesh_release(&owned);command_texture_release(&texture);goto done;
   }
   if(patch&&(q->patch_owner!=patch||q->patch_sequence!=patch_sequence||q->command!=command)){
    ssx3_renderer_native_fail(renderer);grid_reader_release(&grid);patch_reader_release(&patch);owned_mesh_release(&owned);command_texture_release(&texture);goto done;
   }
   if(owned&&(q->owned_mesh!=owned||q->command!=command)){ssx3_renderer_native_fail(renderer);grid_reader_release(&grid);patch_reader_release(&patch);owned_mesh_release(&owned);command_texture_release(&texture);goto done;}
   if(!owned&&q->owned_mesh){owned=q->owned_mesh;if(!owned_mesh_retain(owned)){ssx3_renderer_native_fail(renderer);grid_reader_release(&grid);patch_reader_release(&patch);command_texture_release(&texture);goto done;}}
   struct ssx3_menu_scene_lifetime *borrow=q->mesh_lifetime;
   if(borrow && !ssx3_menu_scene_lifetime_retain_existing(borrow)) {
    ssx3_renderer_native_fail(renderer);grid_reader_release(&grid);patch_reader_release(&patch);owned_mesh_release(&owned);command_texture_release(&texture);goto done;
   }
   if(!grid&&!patch)command=q->command;
   uint32_t previous_view=renderer->profile_view;
   renderer->profile_view=q->view_index;
   command->ops->execute(command,renderer);
   renderer->profile_view=previous_view;
   /* State application can reenter Source. The captured patch selector is
    * still read by execute, so its image loan must span the entire call. */
   patch_reader_consume_model_textures(patch);
   owned_mesh_release(&owned);
   ssx3_menu_scene_lifetime_release(&borrow);
   if(!ssx3_renderer_has_error(renderer)){patch_reader_consume(patch);patch_reader_consume_models(patch);grid_reader_consume(grid);command_texture_consume(texture);}
   grid_reader_release(&grid);
   patch_reader_release(&patch);
   command_texture_release(&texture);
   if (ssx3_renderer_has_error(renderer)) goto done;
   q=active_link(b,q->equal_next);
  } while (q);
  b->cursor=successor(b,b->cursor);
 }
done:
 --b->traversal_depth;reap_discarded(b);
}
int ssx3_command_bank_reset(struct ssx3_command_banks *b,unsigned index)
{
 if(!ssx3_command_bank_preserve_mesh_readers(b,index))return 0;
 struct ssx3_command_bank *bank=&b->bank[index];
 bank->used=0;bank->root=NULL;
 ssx3_command_bank_discard_mesh_root(b,index);return 1;
}
void ssx3_command_bank_select(struct ssx3_command_banks *b,unsigned index)
{
 b->selected=index;
 b->active_root=active_link(b,b->bank[index].root);
}
void ssx3_command_bank_refresh_root(struct ssx3_command_banks *b,unsigned frame_bank)
{ b->active_root=active_link(b,b->bank[frame_bank].root); }

/* 1CDD90 seven-state top-down insertion. Paired native objects preserve the
 * original link equality when an active pool changes. */
static void prepend_equal(struct ssx3_command_record *head,struct ssx3_command_record *n)
{ n->equal_next=head->equal_next; head->equal_next=n; }
static void set_root(struct ssx3_renderer *renderer,struct ssx3_command_banks *b,struct ssx3_command_record *n)
{
 unsigned frame=(unsigned)(renderer->frame_number%2);
 if (frame>1) {ssx3_renderer_native_fail(renderer);return;}
 b->bank[frame].root=n;b->active_root=n;
}
static void ssx3_command_bank_insert_original(struct ssx3_renderer *renderer,struct ssx3_command_banks *b,struct ssx3_command_record *n)
{
 struct ssx3_command_record *p=b->active_root,*next,*l,*r,*parent,*grand,*top,*oldparent;
 n->flag23=0;
 if (!p) {
  set_root(renderer,b,n); n->left=n->right=n->parent=n->equal_next=NULL; n->balance=1;
  b->sort_context->last_inserted=n; return;
 }
 if (!ssx3_command_order_compare(&n->state,n->order_group,&b->sort_context->last_inserted->state,b->sort_context->last_inserted->order_group)) {
  prepend_equal(b->sort_context->last_inserted,n); return;
 }
 if (p->balance==6) {
  p->balance=1; active_link(b,p->left)->balance=1; active_link(b,p->right)->balance=1;
 }
 for (;;) {
  if (p->balance==6) {
   int cmp=ssx3_command_order_compare(&n->state,n->order_group,&p->state,p->order_group);
   if (!cmp) { prepend_equal(p,n); return; }
   next=active_link(b,cmp<0?p->left:p->right);
   l=active_link(b,p->left); r=active_link(b,p->right); parent=active_link(b,p->parent);
   l->balance=1; r->balance=1;
   switch (parent->balance) {
   case 1:
    parent->balance=3; p->balance=same_record(parent->right,p)?4:2; break;
   case 2:
    grand=active_link(b,parent->parent);
    if (same_record(parent->right,p)) {
     parent->right=l; l->parent=parent; grand->left=r; r->parent=grand;
     top=p; oldparent=parent;
    } else {
     grand->left=active_link(b,parent->right); active_link(b,parent->right)->parent=grand;
     top=parent; oldparent=p;
    }
    if (!grand->parent) set_root(renderer,b,top);
    else { struct ssx3_command_record *g=active_link(b,grand->parent);
     if (same_record(g->right,grand)) g->right=top; else g->left=top; }
    top->left=oldparent; top->right=grand; oldparent->balance=5;top->balance=6;grand->balance=7;
    top->parent=grand->parent;oldparent->parent=top;grand->parent=top;
    break;
   case 3:
    parent->balance=6;
    if (same_record(parent->right,p)) { p->balance=7;active_link(b,parent->left)->balance=5; }
    else { p->balance=5;active_link(b,parent->right)->balance=7; }
    break;
   case 4:
    grand=active_link(b,parent->parent);
    if (same_record(parent->left,p)) {
     grand->right=l;l->parent=grand;parent->left=r;r->parent=parent;
     top=p;oldparent=parent;
    } else {
     grand->right=active_link(b,parent->left);active_link(b,parent->left)->parent=grand;
     top=parent;oldparent=p;
    }
    if (!grand->parent) set_root(renderer,b,top);
    else { struct ssx3_command_record *g=active_link(b,grand->parent);
     if (same_record(g->right,grand)) g->right=top; else g->left=top; }
    top->left=grand;top->right=oldparent;grand->balance=5;top->balance=6;oldparent->balance=7;
    top->parent=grand->parent;grand->parent=top;oldparent->parent=top;
    break;
   }
   p=next;
  }
  int cmp=ssx3_command_order_compare(&n->state,n->order_group,&p->state,p->order_group);
  if (!cmp) { prepend_equal(p,n); return; }
  if (cmp>0) {
   if (p->right) { p=active_link(b,p->right); continue; }
   n->left=n->right=n->equal_next=NULL;
   switch (p->balance) {
   case 1:
    p->right=n;n->parent=p;n->balance=4;p->balance=3;return;
   case 2:
    parent=active_link(b,p->parent);grand=active_link(b,parent->parent);
    if (!grand) { n->parent=NULL;set_root(renderer,b,n); }
    else if (same_record(grand->left,parent)) { grand->left=n;n->parent=grand; }
    else { grand->right=n;n->parent=grand; }
    p->right=NULL;p->parent=n;p->balance=5;parent->left=NULL;parent->parent=n;parent->balance=7;
    n->left=p;n->right=parent;n->balance=6;return;
   case 3:
    p->right=n;n->parent=p;n->balance=7;p->balance=6;active_link(b,p->left)->balance=5;return;
   case 4:
    parent=active_link(b,p->parent);grand=active_link(b,parent->parent);
    if (!grand) { p->parent=NULL;set_root(renderer,b,p); }
    else if (same_record(grand->left,parent)) { grand->left=p;p->parent=grand; }
    else { grand->right=p;p->parent=grand; }
    parent->right=NULL;parent->parent=p;parent->balance=5;
    n->left=NULL;n->parent=p;n->balance=7;
    p->left=parent;p->right=n;p->balance=6;return;
   }
  } else {
   if (p->left) { p=active_link(b,p->left); continue; }
   n->left=n->right=n->equal_next=NULL;
   switch (p->balance) {
   case 1:
    p->left=n;n->parent=p;n->balance=2;p->balance=3;return;
   case 2:
    parent=active_link(b,p->parent);grand=active_link(b,parent->parent);
    if (!grand) { p->parent=NULL;set_root(renderer,b,p); }
    else if (same_record(grand->left,parent)) { grand->left=p;p->parent=grand; }
    else { grand->right=p;p->parent=grand; }
    n->right=NULL;n->parent=p;n->balance=5;
    parent->left=NULL;parent->parent=p;parent->balance=7;
    p->left=n;p->right=parent;p->balance=6;return;
   case 3:
    p->left=n;n->parent=p;n->balance=5;p->balance=6;active_link(b,p->right)->balance=7;return;
   case 4:
    parent=active_link(b,p->parent);grand=active_link(b,parent->parent);
    if (!grand) { n->parent=NULL;set_root(renderer,b,n); }
    else if (same_record(grand->left,parent)) { grand->left=n;n->parent=grand; }
    else { grand->right=n;n->parent=grand; }
    parent->right=NULL;parent->parent=n;parent->balance=5;
    p->left=NULL;p->parent=n;p->balance=7;
    n->left=parent;n->right=p;n->balance=6;return;
   }
  }
 }
}

union overlay_node {
 struct ssx3_glyph_command glyph;
 struct ssx3_line_command line;
 struct ssx3_strip_chain_command strip;
};
struct overlay_record {
 struct ssx3_render_state state;
 struct ssx3_game_texture *textures[4];
 union overlay_node *nodes;
 size_t count;
};
struct ssx3_gameplay_overlay {
 struct ssx3_renderer *renderer;
 uint64_t row;
 uint32_t width,height,start,vertices,mask;
 struct ssx3_matrix_slot matrices[32];
 struct ssx3_glyph_vertex *data;
 union overlay_node *nodes;
 size_t count,node_count;
 struct overlay_record records[];
};
void ssx3_gameplay_overlay_release(struct ssx3_gameplay_overlay **slot)
{
 if(!slot||!*slot)return;
 struct ssx3_gameplay_overlay *p=*slot;*slot=NULL;
 for(size_t i=0;i<p->count;i++){
  struct overlay_record *record=&p->records[i];
  for(unsigned j=0;j<4;j++)ssx3_renderer_texture_release_command(&record->textures[j]);
 }
 free(p->nodes);free(p->data);free(p);
}
int ssx3_overlay_vertex_index(uint32_t index,uint32_t count,uint32_t start,uint32_t length,uint32_t destination,
 unsigned billboard,uint32_t *out)
{
 if(!out||billboard>1||!count||start>=0x8000u||length>0x8000u-start||
    destination>=0x8000u||length>0x8000u-destination)return EINVAL;
 uint64_t first=(uint64_t)index<<billboard,span=(uint64_t)count<<billboard;
 if(first<start||first+span>start+length)return ERANGE;
 uint32_t rebased=destination+(uint32_t)first-start;
 if(billboard&&(rebased&1u))return EINVAL;
 *out=rebased>>billboard;return 0;
}
static const struct ssx3_command *overlay_next(const struct ssx3_command *cmd)
{
 if(cmd->ops==&ssx3_glyph_command_ops)return (const void *)((const struct ssx3_glyph_command *)cmd)->next;
 if(cmd->ops==&ssx3_line_command_ops)return (const void *)((const struct ssx3_line_command *)cmd)->next;
 return (const void *)((const struct ssx3_strip_chain_command *)cmd)->next;
}
static int overlay_measure_chain(struct overlay_record *dst,const struct ssx3_command *cmd,size_t *remaining)
{
 if(!cmd||(cmd->ops!=&ssx3_glyph_command_ops&&cmd->ops!=&ssx3_line_command_ops&&
    cmd->ops!=&ssx3_strip_chain_command_ops))return ENOTSUP;
 for(const struct ssx3_command *c=cmd;c;c=overlay_next(c)){
  if(!*remaining||c->ops!=cmd->ops)return EILSEQ;
  --*remaining;++dst->count;
 }
 return 0;
}
static void overlay_copy_chain(struct overlay_record *dst,const struct ssx3_command *cmd)
{
 for(size_t i=0;i<dst->count;i++,cmd=overlay_next(cmd)){
  union overlay_node *n=&dst->nodes[i];
  if(cmd->ops==&ssx3_glyph_command_ops){
   n->glyph=*(const struct ssx3_glyph_command *)cmd;n->glyph.next=NULL;
  }else if(cmd->ops==&ssx3_line_command_ops){
   n->line=*(const struct ssx3_line_command *)cmd;n->line.next=NULL;
  }else{
   n->strip=*(const struct ssx3_strip_chain_command *)cmd;n->strip.next=NULL;
  }
 }
}
static int overlay_rebase(const struct ssx3_gameplay_overlay *p,const struct overlay_record *record,
 uint32_t destination,union overlay_node *nodes)
{
 for(size_t i=0;i<record->count;i++){
  union overlay_node *n=&nodes[i],*next=i+1<record->count?n+1:NULL;
  if(nodes!=record->nodes)*n=record->nodes[i];
  uint32_t first;
  if(n->glyph.base.ops==&ssx3_glyph_command_ops){
   int e=ssx3_overlay_vertex_index((uint32_t)n->glyph.first_vertex,4,p->start,p->vertices,destination,n->glyph.mode,&first);
   if(e)return e;
   n->glyph.first_vertex=(int16_t)first;n->glyph.next=next?&next->glyph:NULL;
  }else if(n->line.base.ops==&ssx3_line_command_ops){
   int e=ssx3_overlay_vertex_index(n->line.first_vertex,n->line.vertex_count,p->start,p->vertices,destination,0,&first);
   if(e)return e;
   n->line.first_vertex=first;n->line.next=next?&next->line:NULL;
  }else{
   int e=ssx3_overlay_vertex_index(n->strip.first_vertex,n->strip.count,p->start,p->vertices,destination,0,&first);
   if(e)return e;
   n->strip.first_vertex=first;n->strip.next=next?&next->strip:NULL;
  }
 }
 return 0;
}
int ssx3_gameplay_overlay_capture(struct ssx3_gameplay_overlay **out,struct ssx3_renderer *r,
 struct ssx3_command_banks *banks,size_t begin,uint32_t first,uint64_t row)
{
 if(!out||*out||!r||!banks||!r->owner||!r->graphics||!r->mapped_quad_vertices)return EINVAL;
 unsigned bank=(unsigned)(r->frame_number%2);
 if(bank>1||!r->matrix_banks[bank]||!banks->bank[bank].records)return ENODATA;
 size_t used=banks->bank[bank].used;
 if(begin>used||used>SSX3_RENDER_COMMAND_CAPACITY||first>r->quad_vertices_used||r->quad_vertices_used>0x8000u)return ERANGE;
 struct ssx3_gameplay_overlay *p=calloc(1,sizeof *p+(used-begin)*sizeof p->records[0]);if(!p)return ENOMEM;
 p->renderer=r;p->row=row;p->width=r->graphics->default_width;p->height=r->graphics->default_height;
 p->start=first&~1u;p->vertices=used==begin?0:r->quad_vertices_used-p->start;
 if(p->vertices){
  p->data=malloc(p->vertices*sizeof *p->data);if(!p->data){free(p);return ENOMEM;}
  memcpy(p->data,(const struct ssx3_glyph_vertex *)r->mapped_quad_vertices+p->start,p->vertices*sizeof *p->data);
 }
 int e=0;size_t remaining=0x8000;
 for(size_t i=begin;i<used;i++){
  const struct ssx3_command_record *src=&banks->bank[bank].records[i];
  if(src->renderer!=r||src->layer!=SSX3_RENDER_LAYER_UI||src->owned_mesh||src->mesh_lifetime||src->grid_owner||src->patch_owner){
   e=ENOTSUP;goto fail;
  }
  struct overlay_record *record=&p->records[p->count++];
  record->state=src->state;
  unsigned slot=src->state.sort_mode&31u;
  p->matrices[slot]=r->matrix_banks[bank][slot];p->mask|=1u<<slot;
  if(ssx3_native_float_equal(p->matrices[slot].key.projection,-1.0f)){e=ENODATA;goto fail;}
  for(unsigned j=0;j<4;j++){
   int id=record->state.texture_id[j];if(id<0)continue;
   if(id>=2048||!ssx3_renderer_texture_capture_command(r,id,&record->textures[j])){e=ERANGE;goto fail;}
   if((record->textures[j]&&record->textures[j]->movie_image)||
      (src->texture_owner&&src->texture_owner->textures[j]!=record->textures[j])){e=ESTALE;goto fail;}
  }
  e=overlay_measure_chain(record,src->command,&remaining);if(e)goto fail;
 }
 p->node_count=0x8000u-remaining;
 if(p->node_count){
  p->nodes=calloc(p->node_count,sizeof *p->nodes);if(!p->nodes){e=ENOMEM;goto fail;}
  union overlay_node *nodes=p->nodes;
  for(size_t i=0;i<p->count;i++){
   struct overlay_record *record=&p->records[i];
   record->nodes=nodes;nodes+=record->count;
   overlay_copy_chain(record,banks->bank[bank].records[begin+i].command);
   e=overlay_rebase(p,record,p->start,record->nodes);if(e)goto fail;
  }
 }
 *out=p;return 0;
fail:
 ssx3_gameplay_overlay_release(&p);return e;
}
int ssx3_gameplay_overlay_ready(const struct ssx3_gameplay_overlay *p,struct ssx3_renderer *r,uint64_t row)
{
 if(!p||!r||!r->graphics||p->renderer!=r||p->row!=row||
    p->width!=r->graphics->default_width||p->height!=r->graphics->default_height)return EAGAIN;
 for(size_t i=0;i<p->count;i++)for(unsigned j=0;j<4;j++){
  const struct overlay_record *record=&p->records[i];
  int id=record->state.texture_id[j];
  if(id>=0&&r->textures.entry[id]!=record->textures[j])return ESTALE;
 }
 return 0;
}
static void overlay_destroy(struct ssx3_command *cmd)
{free(cmd);}
int ssx3_gameplay_overlay_submit(const struct ssx3_gameplay_overlay *p,struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{
 if(!r||!p||!banks||p->renderer!=r||!r->mapped_quad_vertices||r->command_layer!=SSX3_RENDER_LAYER_UI)return EINVAL;
 if(!p->count)return 0;
 unsigned bank=(unsigned)(r->frame_number%2);
 if(bank>1||!r->matrix_banks[bank]||banks->bank[bank].used>SSX3_RENDER_COMMAND_CAPACITY-p->count)return ENOSPC;
 uint32_t dest=(r->quad_vertices_used+1u)&~1u;
 if(r->quad_vertices_used>=0x8000u||p->vertices>0x8000u-dest)return ENOSPC;
 struct ssx3_matrix_slot *slots=r->matrix_banks[bank];unsigned remap[32]={0},next=0;
 for(unsigned i=0;i<32;i++)if(p->mask&(1u<<i)){
  while(next<32&&!ssx3_native_float_equal(slots[next].key.projection,-1.0f))++next;
  if(next==32)return ENOSPC;
  remap[i]=next++;
 }
 if(!p->nodes||!p->node_count||!p->data||!p->vertices)return EINVAL;
 union overlay_node *nodes=malloc(p->node_count*sizeof *nodes);if(!nodes)return ENOMEM;
 struct ssx3_owned_mesh_command *held=malloc(sizeof *held);
 if(!held){free(nodes);return ENOMEM;}
 *held=(struct ssx3_owned_mesh_command){(struct ssx3_command *)nodes,overlay_destroy,1};
 for(size_t i=0;i<p->count;i++){
  const struct overlay_record *record=&p->records[i];
  int error=overlay_rebase(p,record,dest,nodes+(record->nodes-p->nodes));
  if(error){owned_mesh_release(&held);return error;}
 }
 for(unsigned i=0;i<32;i++)if(p->mask&(1u<<i)){
  slots[remap[i]]=p->matrices[i];++r->matrix_bank_enabled[bank];
 }
 memcpy((struct ssx3_glyph_vertex *)r->mapped_quad_vertices+dest,p->data,p->vertices*sizeof *p->data);
 r->quad_vertices_used=dest+p->vertices;
 unsigned prior=r->matrix_previous,dirty=r->matrix_dirty;
 int e=0;
 for(size_t i=0;i<p->count;i++){
  const struct overlay_record *record=&p->records[i];
  union overlay_node *copy=nodes+(record->nodes-p->nodes);
  r->matrix_previous=remap[record->state.sort_mode&31u];r->matrix_dirty=0;
  struct ssx3_command_record *queued=ssx3_command_bank_reserve(r,banks,&record->state);
  if(!queued||queued->owned_mesh||queued->mesh_lifetime||queued->grid_owner||queued->patch_owner||
     queued->loan_sequence==UINT64_MAX||!ssx3_command_record_attach_live_textures(queued,(struct ssx3_command *)copy)){
   e=r->native_error?r->native_error:EIO;break;
  }
  ++held->refs;++queued->loan_sequence;queued->owned_mesh=held;
 }
 owned_mesh_release(&held);
 r->matrix_previous=prior;r->matrix_dirty=dirty;return e;
}
