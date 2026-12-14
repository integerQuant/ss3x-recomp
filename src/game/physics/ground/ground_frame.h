#ifndef SSX3_NATIVE_PLAYER_GROUND_FRAME_H
#define SSX3_NATIVE_PLAYER_GROUND_FRAME_H
struct ssx3_player;struct ssx3_player_reset_services;struct ssx3_replay_input_record;
/*381B0: source-ordered submode1 frame on an already admitted packet.
 *Full Player dispatch retains its guard before reading/recording Replay. */
int ssx3_player_ground_lean_frame(struct ssx3_player *,const struct ssx3_player_reset_services *,
 const struct ssx3_replay_input_record *);
/*38690's complete final Rider selection, after its contact/input/reaction
 * operations. The full ground dispatcher remains separately admitted. */
int ssx3_player_ground_select_animation(struct ssx3_player *,const struct ssx3_player_reset_services *,float posture,float steer);
/*38690 frame on an already admitted packet, including the wall attempt. */
int ssx3_player_ground_frame(struct ssx3_player *,const struct ssx3_player_reset_services *,const struct ssx3_replay_input_record *);
/*383E0 submode3 frame on an already admitted packet. */
int ssx3_player_trick_return_frame(struct ssx3_player *,const struct ssx3_player_reset_services *,const struct ssx3_replay_input_record *);
/*3A4A0 submode4 frame on an already admitted packet. */
int ssx3_player_air_input_frame(struct ssx3_player *,const struct ssx3_player_reset_services *,const struct ssx3_replay_input_record *);
/*38EF0 submode10 four-phase contact-recovery owner. */
int ssx3_player_contact_recovery_frame(struct ssx3_player *,const struct ssx3_player_reset_services *);
/*3B870 submode7 landing input with the special-trick transfer. */
int ssx3_player_landing_frame(struct ssx3_player *,const struct ssx3_player_reset_services *,const struct ssx3_replay_input_record *);
/*3F4F0 submode12 special-trick input. */
int ssx3_player_special_trick_frame(struct ssx3_player *,const struct ssx3_player_reset_services *,const struct ssx3_replay_input_record *);
/*412C0: embedded bailout packet operation. Full frame admission stays guarded. */
int ssx3_player_bailout_frame(struct ssx3_player *,const struct ssx3_player_reset_services *,const struct ssx3_replay_input_record *);
/*3D650: rotation packet operation on its actual Player owner. */
int ssx3_player_rotation_frame(struct ssx3_player *,const struct ssx3_player_reset_services *,const struct ssx3_replay_input_record *);
#endif
