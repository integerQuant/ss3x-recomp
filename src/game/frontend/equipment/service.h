#ifndef SSX3_NATIVE_EQUIPMENT_SERVICE_H
#define SSX3_NATIVE_EQUIPMENT_SERVICE_H
#include <stdint.h>
struct ssx3_game_services_owner;
struct ssx3_bolt_equipment;
/* Borrow the live kind-9 profile equipment on Source. Its process owner must
 * outlive the borrower. The current character is read from actual selection. */
int ssx3_equipment_service_current(struct ssx3_game_services_owner *,unsigned player,
 int32_t *character,struct ssx3_bolt_equipment **equipment,int32_t *credit,int *error);
/* 4D5C0 operates on the same actual profile and publishes its real balance. */
int ssx3_equipment_service_purchase(struct ssx3_game_services_owner *,unsigned player,
 unsigned character,int32_t identifier,int debit,int32_t *remaining,int *error);
#endif
