#include "frontend/scenes/angle.h"
float ssx3_menu_direction_atan(float quotient)
{
 float angle;
 /* FPATAN is a native instruction under the fixed thread policy. It does not
  * consult x87 precision control; no save/restore or emulated FP state. */
 __asm__ volatile("flds %1\n\tfld1\n\tfpatan\n\tfstps %0"
                  : "=m"(angle) : "m"(quotient) : "st", "st(1)");
 return angle;
}
