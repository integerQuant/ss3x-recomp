#ifndef SSX3_NATIVE_PLAYER_COMPUTER_INPUT_H
#define SSX3_NATIVE_PLAYER_COMPUTER_INPUT_H
struct ssx3_player_process;
void ssx3_player_computer_stages_init(struct ssx3_player_process *);
struct ssx3_player;struct ssx3_replay_input_record;
int ssx3_player_computer_read_input(struct ssx3_player *,struct ssx3_replay_input_record *);
#endif
