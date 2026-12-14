/* Internal continuation of 13B970 after its actual position and colour stores.
 * `forward` and `side` are computed by that update from the live Player pose;
 * this is not an entry point for externally supplied history cells. */
static float trail_dot4(__m128 a,__m128 b)
{
 __m128 v=_mm_mul_ps(a,b);
 v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0xb1));
 v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0x4e));
 return _mm_cvtss_f32(v);
}
static __m128 trail_point(const float p[3])
{ return _mm_set_ps(1.0f,p[2],p[1],p[0]); }
static void trail_copy_point(struct ssx3_player_board_trail *o,unsigned dl,unsigned di,unsigned sl,unsigned si)
{
 memcpy(o->positions[dl][di],o->positions[sl][si],sizeof o->positions[0][0]);
 o->position_written[dl][di]=o->position_written[sl][si];
}
static void trail_copy_color(struct ssx3_player_board_trail *o,unsigned dl,unsigned di,unsigned sl,unsigned si)
{
 memcpy(&o->colors[dl][di],&o->colors[sl][si],sizeof o->colors[0][0]);
 o->color_bytes_written[dl][di]=o->color_bytes_written[sl][si];
}
static void trail_offset_point(struct ssx3_player_board_trail *o,unsigned dl,unsigned di,
 unsigned sl,unsigned si,__m128 forward)
{
 __m128 v=_mm_add_ps(trail_point(o->positions[sl][si]),_mm_mul_ps(forward,_mm_set1_ps(5.0f)));
 float tmp[4];_mm_storeu_ps(tmp,v);memcpy(o->positions[dl][di],tmp,sizeof o->positions[0][0]);
 o->position_written[dl][di]=1;
}
static float trail_gain(uint32_t *state,float range)
{
 *state=((*state*UINT32_C(0x18fcd)-UINT32_C(0x16af84))&UINT32_C(0x7fffff))|UINT32_C(0x3f800000);
 float value;memcpy(&value,state,sizeof value);
 double f=ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_load_extended(value),1.0f);
 double span=ssx3_native_pc24_sub_extended(range,0.0f);
 double gain=ssx3_native_pc24_mul_registers(span,f);
 gain=ssx3_native_pc24_add_registers(gain,ssx3_native_pc24_load_extended(1.0f));
 gain=ssx3_native_pc24_add_registers(gain,ssx3_native_pc24_load_extended(0.0f));
 return ssx3_native_pc24_store_extended(gain);
}
static int trail_history_continue(struct ssx3_player_board_trail *o,struct ssx3_player *p,
 __m128 forward,__m128 side,uint32_t *rng,float random_range)
{
 unsigned cur=(unsigned)o->cursor,prev=(cur+63u)&63u;
 if(!o->position_written[0][prev]||!o->position_written[1][prev]||
    !o->position_written[0][cur]||!o->position_written[1][cur])return ENODATA;
 __m128 old0=trail_point(o->positions[0][prev]),old1=trail_point(o->positions[1][prev]);
 int neg0=ssx3_native_original_compare_f32(trail_dot4(_mm_sub_ps(trail_point(o->positions[0][cur]),old0),forward),0.0f)==SSX3_NUM_LESS;
 int neg1=ssx3_native_original_compare_f32(trail_dot4(_mm_sub_ps(trail_point(o->positions[1][cur]),old1),forward),0.0f)==SSX3_NUM_LESS;
 if(neg0&&neg1){
  trail_offset_point(o,3,cur,0,prev,forward);trail_copy_point(o,2,cur,3,cur);trail_copy_point(o,0,cur,2,cur);
  trail_offset_point(o,4,cur,1,prev,forward);trail_copy_point(o,5,cur,4,cur);trail_copy_point(o,1,cur,5,cur);
 }else if(neg0){trail_copy_point(o,3,cur,1,cur);trail_copy_point(o,2,cur,3,cur);trail_copy_point(o,0,cur,2,cur);}
 else if(neg1){trail_copy_point(o,4,cur,0,cur);trail_copy_point(o,5,cur,4,cur);trail_copy_point(o,1,cur,5,cur);}
 if(o->mode==0){
  unsigned start=(prev+63u)&63u;
  for(unsigned i=0;i<6;i++){
   trail_copy_point(o,i,start,1,prev);trail_copy_color(o,i,start,1,prev);
   ((uint8_t *)&o->colors[i][start])[3]=0;o->color_bytes_written[i][start]|=8u;
   ((uint8_t *)&o->colors[i][prev])[3]=0;o->color_bytes_written[i][prev]|=8u;
  }
  trail_copy_point(o,3,prev,0,prev);trail_copy_point(o,2,prev,3,prev);
  trail_copy_point(o,4,prev,1,prev);trail_copy_point(o,5,prev,4,prev);
  for(unsigned i=0;i<3;i++)if(o->used<64)++o->used;
  o->mode=1;
 }
 float alignment=trail_dot4(forward,_mm_loadu_ps(o->previous));
 if(ssx3_player_board_trail_advance_needed(o,p->surface_contact_position,
   p->effect_owner_active,p->effect_flag_a87,p->effect_flag_aac,alignment)){
  _mm_storeu_ps(o->direction,side);
  if(o->used>2){
   unsigned prior=(prev+63u)&63u,older=(prior+63u)&63u;
   if(!o->position_written[0][prior]||!o->position_written[0][older]||
      !o->position_written[1][prior]||!o->position_written[1][older])return ENODATA;
   float d0=trail_dot4(_mm_sub_ps(trail_point(o->positions[0][prev]),trail_point(o->positions[0][prior])),
                       _mm_sub_ps(trail_point(o->positions[0][prior]),trail_point(o->positions[0][older])));
   float d1=trail_dot4(_mm_sub_ps(trail_point(o->positions[1][prev]),trail_point(o->positions[1][prior])),
                       _mm_sub_ps(trail_point(o->positions[1][prior]),trail_point(o->positions[1][older])));
   if(ssx3_native_original_compare_f32(d0,0.0f)==SSX3_NUM_LESS||ssx3_native_original_compare_f32(d1,0.0f)==SSX3_NUM_LESS){
    if(o->seam_cursor<0||o->seam_cursor>=48)return ERANGE;
    o->seam_slots[o->seam_cursor]=(int16_t)prior;o->seam_cursor=(o->seam_cursor+1)%48;
   }else for(unsigned i=0;i<48;i++)if(o->seam_slots[i]==(int16_t)prior){o->seam_slots[i]=-1;break;}
  }
  o->gain[0]=trail_gain(rng,random_range);o->gain[1]=trail_gain(rng,random_range);
  unsigned next=(cur+1u)&63u;o->cursor=(int32_t)next;if(o->used<64)++o->used;
  for(unsigned i=0;i<6;i++){trail_copy_point(o,i,next,i,cur);trail_copy_color(o,i,next,i,cur);}
  o->mode=2;
 }
 _mm_storeu_ps(o->previous,forward);o->draw_bank=1-o->draw_bank;return 0;
}
