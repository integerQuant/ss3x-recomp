struct shared_fixture_loan {size_t section_cursor;int section,track,sound,markers,sky,occlusion,group3,group9,request3,request9;unsigned char *prior_path;};
struct shared_fixture {
 void *body_payload;
 int (*body_retire)(void *);
 struct player_speech_fixture *f;
 struct ssx3_command_banks *banks;
 struct shared_fixture_loan loan;
 int qualification_map_owned;
 int map_owned,actor_owned,effects_owned,registry_owned,property_owned,world_started;
 int first_error,reported,profile,setup_complete,closed,course_owned,body_only;
 int pending_error;
 const char *pending_stage;
 const char *stage,*first_stage;
};
