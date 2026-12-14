/* 13BB8B..13D6E9 on a live Player. */
static int trail_positive(struct ssx3_player *p,const struct ssx3_player_board_trail_tuning *t,
 struct ssx3_render_world *world,const struct ssx3_player_process *process)
{
 struct ssx3_player_board_trail *o=&p->physics.effects.board_trail;
 if(o->cursor<0||o->cursor>=64||o->used<0||o->used>64)return ERANGE;
 if(!o->positions||!o->colors||!o->coordinates||!world||!p->scene_lifetime)return ENODATA;
 if(p->selection_index<0||p->selection_index>=8)return ERANGE;
 if(o->mode==0)o->cursor=(o->cursor+3)&63;
 double sf=ssx3_native_pc24_mul_extended(ssx3_native_pc24_load_extended(t->rate_b8),o->surface_factor);
 o->scaled_factor=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(sf,t->rate_b4));
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
 int32_t bone=p->load_prefix.binding.board_child;
 if(!scene||!scene->scaled_pose||bone<0||(size_t)bone>=scene->pose_count)return ENODATA;
 const float *m=scene->scaled_pose[bone];
 __m128 center=_mm_loadu_ps(m+12),axis=_mm_loadu_ps(m),z=_mm_loadu_ps(m+8);
 __m128 width=_mm_mul_ps(axis,_mm_set1_ps(87.5f)),depth=_mm_mul_ps(z,_mm_set1_ps(17.5f));
 __m128 left=_mm_sub_ps(center,width),right=_mm_add_ps(center,width),corners[4];
 int flag_group=p->effect_owner_active&&!p->effect_flag_a87&&p->effect_flag_aac&&p->effect_flag_aad;
 if(p->physics.mode!=0&&!flag_group){
  int hand0=p->load_prefix.binding.left_hand,hand1=p->load_prefix.binding.right_hand;
  if(hand0<0||hand1<0||(size_t)hand0>=scene->pose_count||(size_t)hand1>=scene->pose_count)return ENODATA;
  corners[1]=_mm_loadu_ps(scene->scaled_pose[hand0]+12);
  corners[0]=_mm_loadu_ps(scene->scaled_pose[hand1]+12);
  if(p->pose_override){
   int foot0=p->load_prefix.binding.left_foot,foot1=p->load_prefix.binding.right_foot;
   if(foot0<0||foot1<0||(size_t)foot0>=scene->pose_count||(size_t)foot1>=scene->pose_count)return ENODATA;
   corners[3]=_mm_loadu_ps(scene->scaled_pose[foot0]+12);
   corners[2]=_mm_loadu_ps(scene->scaled_pose[foot1]+12);
  }else{
   corners[3]=_mm_add_ps(left,depth);corners[2]=_mm_sub_ps(left,depth);
  }
 }else{
  if(p->animation_state_398){
   const struct ssx3_menu_animation_owner *animation=p->load_prefix.animation.animation;
   if(!animation||!animation->lists)return ENODATA;
   unsigned selection=animation->current[2];int special=selection>=0x17&&selection<=0x1e;
   if((special&&!p->current_stance)||(!special&&p->current_stance))
    right=_mm_add_ps(right,_mm_mul_ps(axis,_mm_set1_ps(-140.0f)));
   else left=_mm_add_ps(left,_mm_mul_ps(axis,_mm_set1_ps(140.0f)));
  }
  corners[0]=_mm_sub_ps(right,depth);corners[1]=_mm_add_ps(right,depth);
  corners[2]=_mm_sub_ps(left,depth);corners[3]=_mm_add_ps(left,depth);
 }
 __m128 velocity=_mm_loadu_ps(p->velocity),n=_mm_mul_ps(velocity,velocity);
 n=_mm_add_ps(n,_mm_shuffle_ps(n,n,0xb1));n=_mm_add_ps(n,_mm_shuffle_ps(n,n,0x4e));
 float speed=_mm_cvtss_f32(_mm_sqrt_ps(n));
 __m128 forward;
 enum ssx3_numeric_order cmp=ssx3_native_original_compare_f32(speed,0.01f);
 if(cmp!=SSX3_NUM_LESS){
  __m128 len=_mm_set1_ps(speed),r=_mm_rcp_ps(len);
  forward=_mm_mul_ps(velocity,_mm_sub_ps(_mm_add_ps(r,r),_mm_mul_ps(_mm_mul_ps(len,r),r)));
 }else forward=_mm_loadu_ps(o->previous);
 __m128 normal=_mm_loadu_ps(p->surface_normal);
 float d=trail_dot4(forward,normal);
 forward=trail_normalize(_mm_sub_ps(forward,_mm_mul_ps(normal,_mm_set1_ps(d))),world);
 __m128 fyzx=_mm_shuffle_ps(forward,forward,_MM_SHUFFLE(3,0,2,1));
 __m128 fzxy=_mm_shuffle_ps(forward,forward,_MM_SHUFFLE(3,1,0,2));
 __m128 nyzx=_mm_shuffle_ps(normal,normal,_MM_SHUFFLE(3,0,2,1));
 __m128 nzxy=_mm_shuffle_ps(normal,normal,_MM_SHUFFLE(3,1,0,2));
 __m128 side=_mm_sub_ps(_mm_mul_ps(fyzx,nzxy),_mm_mul_ps(nyzx,fzxy));
 if(ssx3_native_original_compare_f32(trail_dot4(side,_mm_loadu_ps(o->direction)),0.0f)==SSX3_NUM_LESS)
  side=_mm_sub_ps(_mm_loadu_ps(process->impact_zero_direction),side);
 __m128 contact=_mm_loadu_ps(p->surface_contact_position),relative[4];float score[4];
 for(unsigned i=0;i<4;i++){relative[i]=_mm_sub_ps(corners[i],contact);score[i]=trail_dot4(relative[i],side);}
 unsigned max=3,min=3;
 if(ssx3_native_original_compare_f32(score[0],score[1])==SSX3_NUM_GREATER&&
    ssx3_native_original_compare_f32(score[0],score[2])==SSX3_NUM_GREATER&&
    ssx3_native_original_compare_f32(score[0],score[3])==SSX3_NUM_GREATER)max=0;
 else if(ssx3_native_original_compare_f32(score[1],score[0])==SSX3_NUM_GREATER&&
         ssx3_native_original_compare_f32(score[1],score[2])==SSX3_NUM_GREATER&&
         ssx3_native_original_compare_f32(score[1],score[3])==SSX3_NUM_GREATER)max=1;
 else if(ssx3_native_original_compare_f32(score[2],score[0])==SSX3_NUM_GREATER&&
         ssx3_native_original_compare_f32(score[2],score[1])==SSX3_NUM_GREATER&&
         ssx3_native_original_compare_f32(score[2],score[3])==SSX3_NUM_GREATER)max=2;
 if(ssx3_native_original_compare_f32(score[1],score[0])==SSX3_NUM_GREATER&&
    ssx3_native_original_compare_f32(score[2],score[0])==SSX3_NUM_GREATER&&
    ssx3_native_original_compare_f32(score[3],score[0])==SSX3_NUM_GREATER)min=0;
 else if(ssx3_native_original_compare_f32(score[0],score[1])==SSX3_NUM_GREATER&&
         ssx3_native_original_compare_f32(score[2],score[1])==SSX3_NUM_GREATER&&
         ssx3_native_original_compare_f32(score[3],score[1])==SSX3_NUM_GREATER)min=1;
 else if(ssx3_native_original_compare_f32(score[0],score[2])==SSX3_NUM_GREATER&&
         ssx3_native_original_compare_f32(score[1],score[2])==SSX3_NUM_GREATER&&
         ssx3_native_original_compare_f32(score[3],score[2])==SSX3_NUM_GREATER)min=2;
 float height0=ssx3_native_original_sub_f32(trail_dot4(relative[max],normal),t->clearance);
 float height1=ssx3_native_original_sub_f32(trail_dot4(relative[min],normal),t->clearance);
 __m128 projected0=_mm_sub_ps(corners[max],_mm_mul_ps(normal,_mm_set1_ps(height0)));
 __m128 projected1=_mm_sub_ps(corners[min],_mm_mul_ps(normal,_mm_set1_ps(height1)));
 float long0=trail_dot4(_mm_sub_ps(projected0,contact),forward);
 float long1=trail_dot4(_mm_sub_ps(projected1,contact),forward);
 float side0=trail_dot4(_mm_sub_ps(projected0,contact),side);
 float side1=trail_dot4(_mm_sub_ps(projected1,contact),side);
 if(p->physics.mode==2){
  float scaled0=ssx3_native_original_mul_f32(side0,0.75f);
  float scaled1=ssx3_native_original_mul_f32(side1,0.75f);
  __m128 ground=_mm_mul_ps(normal,_mm_set1_ps(t->clearance));
  projected0=_mm_add_ps(_mm_add_ps(contact,_mm_mul_ps(side,_mm_set1_ps(scaled0))),ground);
  projected1=_mm_add_ps(_mm_add_ps(contact,_mm_mul_ps(side,_mm_set1_ps(scaled1))),ground);
 }
 float angle=ssx3_action_atan2(fabsf(long0),fabsf(side0));
 double angle_scaled=ssx3_native_pc24_mul_extended(ssx3_native_pc24_load_extended(angle),0x1.45f306p+0f);
 if(ssx3_native_original_compare_f32(angle,0x1.921fb6p-1f)==SSX3_NUM_GREATER)
  angle_scaled=ssx3_native_pc24_subtract_reverse_memory(angle_scaled,2.0f);
 float blend=ssx3_native_pc24_store_extended(angle_scaled);
 cmp=ssx3_native_original_compare_f32(blend,0.0f);if(cmp==SSX3_NUM_LESS)blend=0.0f;
 else if(ssx3_native_original_compare_f32(blend,1.0f)==SSX3_NUM_GREATER)blend=1.0f;
 float v=ssx3_native_original_mul_f32(speed,0x1.d7dbf6p-9f);
 if(ssx3_native_original_compare_f32(v,1.0f)==SSX3_NUM_GREATER)v=1.0f;
 v=ssx3_native_original_mul_f32(v,blend);
 float shortest=(ssx3_native_original_compare_f32(long1,long0)==SSX3_NUM_GREATER)?long0:long1;
 float advance=ssx3_native_original_mul_f32(v,shortest);
 __m128 base=_mm_add_ps(_mm_add_ps(contact,_mm_mul_ps(normal,_mm_set1_ps(t->clearance))),
                       _mm_mul_ps(forward,_mm_set1_ps(advance)));
 __m128 edge0=_mm_add_ps(base,_mm_mul_ps(side,_mm_set1_ps(side0)));
 __m128 edge1=_mm_add_ps(base,_mm_mul_ps(side,_mm_set1_ps(side1)));
 int e=trail_write_columns(o,p,t,projected0,projected1,edge0,edge1,
                          world->player_effects.records[p->selection_index].color,world);
 if(e)return e;
 return trail_history_continue(o,p,forward,side,&world->particle_inputs.lcg_state,t->random_range);
}
