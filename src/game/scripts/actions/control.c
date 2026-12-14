#include "scripts/actions/control.h"
#include "services/numeric/renderer_numeric.h"

float ssx3_action_control_value(const struct ssx3_native_game_controls *controls,
 uint32_t index,enum ssx3_action_control_property property,
 enum ssx3_action_control_property default_property)
{
 /* Case DEFAULT goes back through the same original property switch. */
 while(property==SSX3_ACTION_CONTROL_DEFAULT)property=default_property;
 if(!controls||controls->count<=0||index>=(uint32_t)controls->count)return 0.0f;
 const struct ssx3_native_game_control *control=&controls->controls[index];
 switch(property){
 case SSX3_ACTION_CONTROL_VALUE:return ssx3_native_original_load_store_f32(control->value);
 case SSX3_ACTION_CONTROL_HELD:return (float)control->active;
 case SSX3_ACTION_CONTROL_PRESSED:return (float)control->pressed;
 case SSX3_ACTION_CONTROL_RELEASED:return (float)control->released;
 case SSX3_ACTION_CONTROL_REPEAT:return (float)control->repeat;
 default:return 0.0f;
 }
}
