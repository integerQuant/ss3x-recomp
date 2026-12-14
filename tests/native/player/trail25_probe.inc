/* Focused representation/publication test; the local pattern is fixture data,
 * not an assertion about values supplied by the original allocator. */
static int ssx3_test_trail25_reuse(const struct ssx3_player_board_trail_uv *uv,
 const float rotation[4],const float zero[4])
{
 struct ssx3_player *p=calloc(1,sizeof *p);if(!p)return ENOMEM;
 struct ssx3_player_board_trail *t=&p->physics.effects.board_trail;
 int e=ssx3_player_board_trail_open(t,uv,rotation,zero);
 if(e){free(p);return e;}
 p->physics.mode=3; /* inactive owner makes 13B820 take no-emission */
 /* Explicit synthetic publication exercises reused backing, not provenance. */
 const uint32_t a[3]={0x3f800000u,0x40000000u,0x40400000u};
 const uint32_t b[3]={0x40800000u,0x40a00000u,0x40c00000u};
 const uint8_t c[4]={0x12,0x34,0x56,0x78};
 memcpy(t->positions[0][63],a,sizeof a);t->position_written[0][63]=1;
 memcpy(t->positions[1][63],b,sizeof b);t->position_written[1][63]=1;
 memcpy(&t->colors[1][63],c,sizeof c);t->color_bytes_written[1][63]=7;
 e=ssx3_player_board_trail_reset(t,uv,rotation,zero);
 if(!e)e=ssx3_player_board_trail_frame_mode3(p);
 if(!e&&(t->mode||t->cursor||t->used||
   memcmp(t->positions[3][63],a,sizeof a)||memcmp(t->positions[2][63],a,sizeof a)||
   memcmp(t->positions[4][63],b,sizeof b)||memcmp(t->positions[5][63],b,sizeof b)))e=EIO;
 for(unsigned i=0;!e&&i<6;i++){
  const uint8_t *color=(const uint8_t *)&t->colors[i][0];
  if(!t->position_written[i][0]||memcmp(t->positions[i][0],b,sizeof b)||
    t->color_bytes_written[i][0]!=15||memcmp(color,c,3)||color[3]||
    !(t->color_bytes_written[i][63]&8))e=EIO;
 }
 /* Reset preserves publication and the no-emission operation can repeat. */
 if(!e)e=ssx3_player_board_trail_reset(t,uv,rotation,zero);
 if(!e)e=ssx3_player_board_trail_frame_mode3(p);
 if(!e&&(t->mode||t->used||!t->position_written[2][63]||
   t->color_bytes_written[1][63]!=15))e=EIO;
 /* Missing backing refuses before the first representation copy. */
 if(!e)e=ssx3_player_board_trail_reset(t,uv,rotation,zero);
 if(!e){float (*saved)[64][3]=t->positions;t->positions=NULL;
  int refusal=ssx3_player_board_trail_frame_mode3(p);t->positions=saved;
  if(refusal!=ENODATA||t->mode!=2)e=EIO;
 }
 ssx3_player_board_trail_close(t);free(p);return e;
}

static int player_trail25_probe(struct ssx3_player *p,
 const struct ssx3_player_reset_services *s)
{
 if(!p||!s||!s->effects||!s->renderer||!s->renderer->owner||
    !s->renderer->owner->world)return EINVAL;
 const struct ssx3_render_world *w=s->renderer->owner->world;
 struct ssx3_player_board_trail *t=&p->physics.effects.board_trail;
 int e=0;
 /* Admit the loaded Human's actual reset state; do not force the gate. */
 if(p->physics.mode!=3||!t->positions||!t->colors||t->mode!=2||t->cursor||t->used||
    !t->position_written[0][63]||!t->position_written[1][63]||
    t->color_bytes_written[1][63]!=15)e=EIO;
 if(!e)e=ssx3_player_board_trail_frame_mode3(p);
 if(!e&&(t->mode||t->cursor||t->used))e=EIO;
 for(unsigned i=0;!e&&i<6;i++){
  if(!t->position_written[i][0]||t->color_bytes_written[i][0]!=15||
     t->color_bytes_written[i][63]!=15||
     ((const uint8_t *)&t->colors[i][0])[3]||
     ((const uint8_t *)&t->colors[i][63])[3])e=EIO;
 }
 if(!e&&(!t->position_written[2][63]||!t->position_written[3][63]||
         !t->position_written[4][63]||!t->position_written[5][63]))e=EIO;
 if(!e)e=ssx3_player_board_trail_reset(t,&s->effects->trail.uv,
                                       w->homogeneous_origin,w->zero_vector);
 if(!e)e=ssx3_player_board_trail_frame_mode3(p);
 if(!e&&(t->mode||t->cursor||t->used||!t->position_written[0][0]||
          t->color_bytes_written[0][0]!=15))e=EIO;
 if(!e)e=ssx3_test_trail25_reuse(&s->effects->trail.uv,
                                  w->homogeneous_origin,w->zero_vector);
 if(!e)fprintf(stderr,"PLAYER_TRAIL25_PASS real_Human_fresh_initialized copy alpha reset_reuse declared_pattern_checks\n");
 return e;
}
