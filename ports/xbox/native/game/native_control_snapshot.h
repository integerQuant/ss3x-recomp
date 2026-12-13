#ifndef SSX3_NATIVE_CONTROL_SNAPSHOT_H
#define SSX3_NATIVE_CONTROL_SNAPSHOT_H
#include <stdint.h>
struct ssx3_native_game_controls;
struct ssx3_native_control_snapshot_owner;
struct ssx3_native_control_snapshot;
int ssx3_native_control_snapshot_owner_open(struct ssx3_native_control_snapshot_owner **);
int ssx3_native_control_snapshot_owner_publish(struct ssx3_native_control_snapshot_owner *,const struct ssx3_native_game_controls *const [4]);
int ssx3_native_control_snapshot_owner_borrow(struct ssx3_native_control_snapshot_owner *,struct ssx3_native_control_snapshot **);
int ssx3_native_control_snapshot_owner_view(const struct ssx3_native_control_snapshot_owner *,const struct ssx3_native_control_snapshot *,unsigned,const struct ssx3_native_game_controls **);
void ssx3_native_control_snapshot_release(struct ssx3_native_control_snapshot **);
int ssx3_native_control_snapshot_retain(struct ssx3_native_control_snapshot *);
int ssx3_native_control_snapshot_owner_close(struct ssx3_native_control_snapshot_owner **);
uint64_t ssx3_native_control_snapshot_sequence(const struct ssx3_native_control_snapshot *);
const struct ssx3_native_game_controls *ssx3_native_control_snapshot_channel(const struct ssx3_native_control_snapshot *,unsigned);
#endif
