#ifndef SSX3_NATIVE_BOLT_EQUIPMENT_H
#define SSX3_NATIVE_BOLT_EQUIPMENT_H
#include "frontend/equipment/bolt_catalog.h"
#include "frontend/scenes/asset_release.h"
struct ssx3_bolt_item;
struct ssx3_bolt_rule;
/* One native owner for the connected59700/59560 equipment entries. This
 * does not replace the remaining59800 character settings/score members. */
struct ssx3_bolt_equipment {
 struct ssx3_bolt_catalog *catalog;
 int16_t *reverse;
 size_t reverse_count,count;
 struct ssx3_menu_asset_identifier entries[0x20d];
 struct ssx3_bolt_item *items,**record_items;
 struct ssx3_bolt_rule *rules;
 int8_t mode;
 unsigned admitted;
};
/* Allocation admits the complete reached ID/group/constraint graph once.
 * It retains partial native ownership for close on a genuine failure. */
enum ssx3_bolt_result ssx3_bolt_equipment_open(struct ssx3_bolt_equipment *,struct ssx3_bolt_catalog *,unsigned mode);
/* Repeated59700 retains its actual reverse allocation and fixed entries.
 * The real caller owns the equipment exclusively throughout this reset. */
enum ssx3_bolt_result ssx3_bolt_equipment_reset(struct ssx3_bolt_equipment *,unsigned mode);
/*4B2D0 per corresponding mode: copy live entries/state without initial_flags,
 * retain the destination reverse allocation and rebind its native graph. */
enum ssx3_bolt_result ssx3_bolt_equipment_copy(struct ssx3_bolt_equipment *destination,
                                           const struct ssx3_bolt_equipment *source);
/*4FA saved-entry transfer retains the source's preexisting reverse table.
 * Valid active IDs may differ/permutate; they are not silently reindexed. */
enum ssx3_bolt_result ssx3_bolt_equipment_restore_entries(struct ssx3_bolt_equipment *,
 const struct ssx3_menu_asset_identifier *,size_t count);
void ssx3_bolt_equipment_close(struct ssx3_bolt_equipment *);
/* Derived metadata may be absent for retained Source identifiers. */
struct ssx3_bolt_binding {struct ssx3_bolt_item *items,**record_items;struct ssx3_bolt_rule *rules;};
enum ssx3_bolt_result ssx3_bolt_equipment_prepare_binding(const struct ssx3_bolt_equipment *,struct ssx3_bolt_catalog *,struct ssx3_bolt_binding *);
void ssx3_bolt_equipment_discard_binding(struct ssx3_bolt_binding *);
void ssx3_bolt_equipment_commit_binding(struct ssx3_bolt_equipment *,struct ssx3_bolt_binding *);
/*59290/58FF0 preserve actual recursive selection and constraint order. */
enum ssx3_bolt_result ssx3_bolt_equipment_set(struct ssx3_bolt_equipment *,int32_t identifier,uint8_t enabled);
/*4D230: copy active bit0x04 into bit0x10, preserving all otherattributes. */
void ssx3_bolt_equipment_restore_active(struct ssx3_bolt_equipment *);
/* 59180 invokes the actual 58FF0 rules even for an already-live item. */
enum ssx3_bolt_result ssx3_bolt_equipment_reapply_rules(struct ssx3_bolt_equipment *,int32_t identifier,uint8_t enabled);
struct ssx3_particle_equipment ssx3_bolt_equipment_view(const struct ssx3_bolt_equipment *);
/* 4D6E0: equipped texture substitution from the live admitted catalog. */
int ssx3_bolt_equipment_texture_path(const struct ssx3_bolt_equipment *,
 const struct ssx3_bolt_catalog *,unsigned mode,size_t record,char out[256]);
#endif
