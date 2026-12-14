/* Real priority scope: only the STRM request joined by reset may bypass the
 * scope. A second, unrelated real request must still be pending afterward. */
struct priority_join_fixture {
 struct ssx3_native_file_channel *files;struct ssx3_native_strm *strm;
 struct ssx3_native_strm_file_entry *entry;struct ssx3_native_file_request unrelated;
 int unrelated_owned,error;
};
static int priority_join_scope(void *context,int priority)
{
 (void)priority;struct priority_join_fixture *f=context;
 f->unrelated=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_OPEN,.priority=80,.input.open={"data/movies/eabig.mad"}};
 if(!ssx3_native_file_submit(f->files,&f->unrelated)){f->error=f->unrelated.result.native_error?f->unrelated.result.native_error:EIO;return 0;}
 f->unrelated_owned=1;
 f->error=ssx3_native_strm_start(f->strm);if(f->error)return 0;
 bool completed=false;f->error=ssx3_native_strm_reset_join_io(f->strm,&completed);
 if(f->error||!completed){if(!f->error)f->error=EIO;return 0;}
 enum ssx3_native_file_cancel_outcome outcome;
 f->error=ssx3_native_file_cancel(f->files,&f->unrelated,&outcome);
 if(f->error||outcome!=SSX3_NATIVE_FILE_CANCEL_PENDING){if(!f->error)f->error=EIO;return 0;}
 if(!ssx3_native_file_retire(f->files,&f->unrelated)){f->error=EIO;return 0;}
 f->unrelated_owned=0;return 1;
}
static int check_priority_join(struct ssx3_native_file_channel *files)
{
 struct priority_join_fixture f={.files=files};const struct ssx3_native_strm_route route={.mask=0,.value=0,.target=1};
 int error=ssx3_native_strm_open(&f.strm,files,0x20000,2,&route,1,1);if(error)return error;
 error=ssx3_native_strm_enqueue_owned(f.strm,"data/movies/eabig.mad",0,0,&f.entry);
 if(!error&&!ssx3_native_file_priority_scope(files,49,priority_join_scope,&f))error=f.error?f.error:EIO;
 if(f.unrelated_owned){enum ssx3_native_file_cancel_outcome outcome;int e=ssx3_native_file_cancel(files,&f.unrelated,&outcome);
  if(!e){int wait_error=0;if(outcome!=SSX3_NATIVE_FILE_CANCEL_PENDING)(void)ssx3_native_file_wait(files,&f.unrelated,&wait_error);
   struct ssx3_native_file *opened=f.unrelated.result.file;
   if(!ssx3_native_file_retire(files,&f.unrelated)&&!error)error=wait_error?wait_error:EIO;
   if(opened){struct ssx3_native_file_request close={.job=SSX3_NATIVE_FILE_CLOSE,.priority=80,.input.close={opened}};
    int close_error=0,submitted=ssx3_native_file_submit(files,&close),waited=0,retired=0;
    if(submitted){waited=ssx3_native_file_wait(files,&close,&close_error);retired=ssx3_native_file_retire(files,&close);}
    if((!submitted||!waited||!retired||close.input.close.file)&&!error)error=close_error?close_error:EIO;}
  }else if(!error)error=e;}
 if(error&&f.entry){bool completed=false;(void)ssx3_native_strm_reset_join_io(f.strm,&completed);}
 if(f.entry){int e=ssx3_native_strm_release_owned(f.strm,&f.entry);if(e&&!error)error=e;}
 struct ssx3_native_file_result result={0};
 for(unsigned i=0;f.strm&&i<10000;i++){
  int e=ssx3_native_strm_close(&f.strm,&result);if(!f.strm){if(e&&!error)error=e;break;}
  if(e!=EAGAIN&&e!=EBUSY){if(!error)error=e;break;}
  int pump_error=0;if(!ssx3_native_file_pump_actor(files,&pump_error)){if(!error)error=pump_error?pump_error:EIO;break;}
 }
 if(f.strm&&!error)error=EBUSY;return error;
}
