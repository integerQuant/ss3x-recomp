#ifndef SSX3_NATIVE_SHARED_FIXTURE_SELECTION_H
#define SSX3_NATIVE_SHARED_FIXTURE_SELECTION_H
#include <stdlib.h>
static inline const char *ssx3_native_fixture_case(void)
{
 const char *value=getenv("SSX3_NATIVE_TEST_FIXTURE");
 if(value&&*value)return value;
 value=getenv("SSX3_NATIVE_TEST_ROW44");
 return value&&*value?value:NULL;
}
#endif
