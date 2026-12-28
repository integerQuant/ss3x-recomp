#ifndef SSX3_NATIVE_GAME_VIEW_ALGORITHM_H
#define SSX3_NATIVE_GAME_VIEW_ALGORITHM_H
#include <stdint.h>
struct ssx3_game_view_script_object;struct ssx3_course_trigger_event;
struct ssx3_player;struct ssx3_game_view_process;struct ssx3_render_world;
struct ssx3_game_view_algorithm;struct ssx3_game_view_algorithm_node;
/*5C770's real node state: raw weight and blend step feed67130; the
 * separately stored cubic weight feeds5BFA0's position/target blend. */
struct ssx3_game_view_algorithm_node {
 struct ssx3_game_view_algorithm *algorithm;
 float weight,target,pose_weight;
 struct ssx3_game_view_algorithm_node *previous,*next;
 uint8_t owned;
};
struct ssx3_game_view_algorithm_list {
 struct ssx3_game_view_algorithm_node *first;
 uint32_t count;
 struct ssx3_game_view_algorithm_node *retiring; /* Unlinked native destructor prefix on failure. */
};
/*609E0/60A90/60D60 share the reconstructed base but retain their actual
 * selection and mutable class tuning. Other classes still refuse. */
int ssx3_game_view_algorithm_authored_preflight(const struct ssx3_course_trigger_event *,int32_t);
int ssx3_game_view_algorithm_create_authored(struct ssx3_player *,struct ssx3_game_view_process *,const struct ssx3_render_world *,const float [4],const float [4],const struct ssx3_course_trigger_event *,int32_t,struct ssx3_game_view_algorithm **);
int ssx3_game_view_algorithm_selection_preflight(struct ssx3_player *,struct ssx3_game_view_process *,int32_t);
int ssx3_game_view_algorithm_create_replay_selection(struct ssx3_player *,struct ssx3_game_view_process *,const struct ssx3_render_world *,const float [4],const float [4],int32_t,struct ssx3_game_view_algorithm **);
int ssx3_game_view_algorithm_create_mode44(struct ssx3_player *,struct ssx3_game_view_process *,const struct ssx3_render_world *,const float [4],const float [4],struct ssx3_game_view_algorithm **);
int ssx3_game_view_algorithm_create_mode42(struct ssx3_player *,struct ssx3_game_view_process *,const struct ssx3_render_world *,const float [4],const float [4],struct ssx3_game_view_algorithm **);
int ssx3_game_view_algorithm_create_chase(struct ssx3_player *,struct ssx3_game_view_process *,
  const struct ssx3_render_world *,const float refinement[4],const float half[4],
  struct ssx3_game_view_algorithm **);
int ssx3_game_view_algorithm_create_chase_selection(struct ssx3_player *,struct ssx3_game_view_process *,
  const struct ssx3_render_world *,const float refinement[4],const float half[4],int32_t selection,
  struct ssx3_game_view_algorithm **);
int ssx3_game_view_algorithm_create_script_class0(struct ssx3_game_view_script_object *,
 const struct ssx3_render_world *,struct ssx3_game_view_algorithm **);
int ssx3_game_view_algorithm_create_script_class1(struct ssx3_game_view_script_object *,
 const struct ssx3_render_world *,struct ssx3_game_view_algorithm **);
int ssx3_game_view_algorithm_create_script_class2(struct ssx3_game_view_script_object *,
 const struct ssx3_render_world *,struct ssx3_game_view_algorithm **);
int ssx3_game_view_algorithm_create_script_class3(struct ssx3_game_view_script_object *,
 const struct ssx3_render_world *,struct ssx3_game_view_algorithm **);
int ssx3_game_view_script_algorithms_frame(struct ssx3_game_view_algorithm_list *,uint32_t tick);
int ssx3_game_view_algorithms_remove_exact(struct ssx3_game_view_algorithm_list *,struct ssx3_game_view_algorithm *);
int ssx3_game_view_algorithm_destroy(struct ssx3_game_view_algorithm **);
/* 5E4A0/5E4E0: real Manual/Editor storage. Their inherited 5CD00 reset
 * is empty in the original; input-driven update is a separate operation. */
int ssx3_game_view_algorithm_create_manual(const float origin[4],int editor,
 struct ssx3_game_view_algorithm **);
const struct ssx3_player *ssx3_game_view_algorithm_player(struct ssx3_game_view_algorithm *);
int ssx3_game_view_algorithm_retarget(struct ssx3_game_view_algorithm *,struct ssx3_player *,struct ssx3_player *);
int ssx3_game_view_algorithm_reset(struct ssx3_game_view_algorithm *,uint32_t tick);
/* Virtual +8 differs from +0C: reset only the supplied Player identity. */
int ssx3_game_view_algorithm_reset_player(struct ssx3_game_view_algorithm *,int32_t identity,uint32_t tick);
int32_t ssx3_game_view_algorithm_selection(const struct ssx3_game_view_algorithm *);
struct ssx3_game_view_algorithm_sample {
 float position[4],orientation[4],projection[3],target[4];
 uint8_t blended; /* A blended eye/target requires the embedded63C40/641D0 caller. */
};
/*67130: update head, approach/cubic weights, retire or update outgoing nodes. */
int ssx3_game_view_algorithms_frame(struct ssx3_game_view_algorithm_list *,uint32_t tick);
/*5CDE0/5CE00/5CE10: actual Manual/Editor input setters, not a pose override. */
int ssx3_game_view_algorithm_manual_input(struct ssx3_game_view_algorithm *,const float position[4],float first_angle,float second_angle);
/* Virtual +4. Manual/Editor execute5CF10; Chase copies62600's stored pose. */
int ssx3_game_view_algorithm_sample(struct ssx3_game_view_algorithm *,const struct ssx3_render_world *,struct ssx3_game_view_algorithm_sample *);
/*5BFA0: single virtual pose, or actual weighted eye/target positions. No
 * quaternion interpolation; projection uses the distinct raw weights later. */
int ssx3_game_view_algorithms_pose(struct ssx3_game_view_algorithm_list *,const struct ssx3_render_world *,struct ssx3_game_view_algorithm_sample *);
int ssx3_game_view_algorithms_projection(const struct ssx3_game_view_algorithm_list *,float projection[3]);
/* 5C770 resets the actual algorithm before allocating and linking the node.
 * A successful owned insertion transfers ownership; a borrowed one does not. */
int ssx3_game_view_algorithms_insert(struct ssx3_game_view_algorithm_list *,
 struct ssx3_game_view_algorithm **,float blend,uint8_t owned,uint32_t tick);
int ssx3_game_view_algorithms_reset(struct ssx3_game_view_algorithm_list *,uint32_t tick);
int ssx3_game_view_algorithms_close(struct ssx3_game_view_algorithm_list *);
#endif
