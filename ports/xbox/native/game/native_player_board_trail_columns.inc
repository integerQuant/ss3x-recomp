/* 13C5F8..13CBD6: actual six-lane writers, after the update has resolved
 * its two pose-derived projected edges. This is internal to that operation. */
static __m128 trail_normalize(__m128 v,const struct ssx3_render_world *world)
{
 __m128 n=_mm_mul_ps(v,v);n=_mm_add_ps(n,_mm_shuffle_ps(n,n,0xb1));
 n=_mm_add_ps(n,_mm_shuffle_ps(n,n,0x4e));
 __m128 r=_mm_rsqrt_ps(n);
 __m128 corrected=_mm_mul_ps(_mm_sub_ps(_mm_loadu_ps(world->normalization_refinement),_mm_mul_ps(_mm_mul_ps(n,r),r)),r);
 return _mm_mul_ps(_mm_mul_ps(corrected,_mm_loadu_ps(world->normalization_half)),v);
}
static void trail_store_point(struct ssx3_player_board_trail *o,unsigned lane,unsigned slot,__m128 v)
{
 float a[4];_mm_storeu_ps(a,v);memcpy(o->positions[lane][slot],a,sizeof o->positions[0][0]);
 o->position_written[lane][slot]=1;
}
static uint32_t trail_color(const float c[4])
{
 uint32_t v[4];
 for(unsigned i=0;i<4;i++){
  float x=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(ssx3_native_pc24_load_extended(c[i]),255.0f));
  enum ssx3_numeric_order a=ssx3_native_original_compare_f32(x,0.0f);
  if(a==SSX3_NUM_LESS)x=0.0f;
  else if(ssx3_native_original_compare_f32(x,255.0f)==SSX3_NUM_GREATER)x=255.0f;
  v[i]=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_load_extended(x));
 }
 return (v[0]<<24)|(v[1]<<16)|(v[2]<<8)|v[3];
}
static int trail_write_columns(struct ssx3_player_board_trail *o,struct ssx3_player *p,
 const struct ssx3_player_board_trail_tuning *t,__m128 projected0,__m128 projected1,
 __m128 edge0,__m128 edge1,const float color[4],const struct ssx3_render_world *world)
{
 unsigned cur=(unsigned)o->cursor,prev=(cur+63u)&63u;
 /* Current column is emitted before the previous, widened edge. */
 trail_store_point(o,2,cur,projected0);trail_store_point(o,0,cur,projected0);trail_store_point(o,3,cur,projected0);
 trail_store_point(o,4,cur,projected1);trail_store_point(o,1,cur,projected1);trail_store_point(o,5,cur,projected1);
 __m128 normal=_mm_loadu_ps(p->surface_normal);
 __m128 spread=trail_normalize(_mm_sub_ps(edge1,edge0),world);
 __m128 width=_mm_mul_ps(spread,_mm_set1_ps(t->width_ac));
 float plane=p->surface_plane_offset_4b4;
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(plane,0.0f);
 float negative=(order==SSX3_NUM_LESS)?plane:0.0f;
 float magnitude=ssx3_native_original_add_f32(ssx3_native_original_negate_f32(negative),10.0f);
 __m128 outer=_mm_mul_ps(_mm_mul_ps(spread,_mm_set1_ps(t->width_b0)),_mm_set1_ps(magnitude));
 __m128 contact=_mm_mul_ps(normal,_mm_set1_ps(negative));
 __m128 depth=_mm_mul_ps(normal,_mm_set1_ps(o->scaled_factor));
 trail_store_point(o,2,prev,_mm_add_ps(_mm_add_ps(_mm_sub_ps(edge0,outer),contact),contact));
 trail_store_point(o,0,prev,_mm_add_ps(_mm_sub_ps(edge0,_mm_mul_ps(width,_mm_set1_ps(o->gain[0]))),depth));
 trail_store_point(o,3,prev,_mm_add_ps(edge0,contact));
 trail_store_point(o,4,prev,_mm_add_ps(edge1,contact));
 trail_store_point(o,1,prev,_mm_add_ps(_mm_add_ps(edge1,_mm_mul_ps(width,_mm_set1_ps(o->gain[1]))),depth));
 trail_store_point(o,5,prev,_mm_add_ps(_mm_add_ps(_mm_add_ps(edge1,outer),contact),contact));
 int e=ssx3_player_board_trail_store_uv(o,prev,&t->uv);if(e)return e;
 for(unsigned i=0;i<6;i++){
  uint32_t packed=trail_color(color);o->colors[i][prev]=packed;o->color_bytes_written[i][prev]=15u;
  o->colors[i][cur]=o->colors[i][prev];o->color_bytes_written[i][cur]=15u;
 }
 return 0;
}
