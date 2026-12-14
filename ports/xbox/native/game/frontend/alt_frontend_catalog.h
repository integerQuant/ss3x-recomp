#ifndef SSX3_NATIVE_ALT_FRONTEND_CATALOG_H
#define SSX3_NATIVE_ALT_FRONTEND_CATALOG_H
#include <stddef.h>
#include <stdint.h>
#include "frontend/ui_file.h"
struct ssx3_frontend_map_catalog;
struct ssx3_grid_descriptor;
/* 70310's initially empty BAM menu; its rows borrow no descriptor storage. */
struct ssx3_alt_frontend_row {char section[16];int32_t course,eligibility;uint8_t enabled;};
struct ssx3_alt_frontend_catalog {struct ssx3_alt_frontend_row rows[22];size_t count,enabled_count;};
/* 1A2A20's original negative return is an empty menu, not a native error. */
int ssx3_alt_frontend_catalog_step(const struct ssx3_alt_frontend_catalog *,int32_t current,int direction,int32_t *out);
int ssx3_alt_frontend_catalog_step_category(const struct ssx3_alt_frontend_catalog *,int32_t current,unsigned category,int direction,int32_t *out);
int ssx3_alt_frontend_catalog_matches(const struct ssx3_alt_frontend_catalog *,int32_t row,unsigned category);
int ssx3_alt_frontend_catalog_build(struct ssx3_alt_frontend_catalog *,const struct ssx3_frontend_map_catalog *,const struct ssx3_grid_descriptor *,int *found);
struct ssx3_native_first_state_process;
struct ssx3_native_file_provider;
struct ssx3_alt_frontend_catalog_file {
 struct ssx3_native_first_state_process *process;
 struct ssx3_native_file_provider *provider;
 struct ssx3_ui_file file;
 int first_error;
};
/* 6F0D0 mounts BAM, reads its real XDB and retires the temporary provider. */
int ssx3_alt_frontend_catalog_load(struct ssx3_alt_frontend_catalog_file *,struct ssx3_native_first_state_process *,const struct ssx3_frontend_map_catalog *,struct ssx3_alt_frontend_catalog *,int *found);
int ssx3_alt_frontend_catalog_file_close(struct ssx3_alt_frontend_catalog_file *);
#endif
