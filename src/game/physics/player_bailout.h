#ifndef SSX3_NATIVE_PLAYER_BAILOUT_H
#define SSX3_NATIVE_PLAYER_BAILOUT_H
#include <stdint.h>
struct ssx3_player;struct ssx3_player_reset_services;
/*2F5B0's actual point/normal/strength inputs. The unused packed source
 * lanes are not an execution layout or an independently owned contact. */
struct ssx3_player_bailout_contact {float point[4],normal[4],strength;};
int ssx3_player_bailout_rebase_animation(struct ssx3_player *,const struct ssx3_player_reset_services *,
 uint32_t selection,uint32_t selector);
int ssx3_player_bailout(struct ssx3_player *,const struct ssx3_player_reset_services *,
 uint32_t selection,int special,int32_t material,const struct ssx3_player_bailout_contact *);
#endif
