#include <mod/amlmod.h>
#include "transparent_buttons.h"

MYMOD(owen.transparentbuttons, TransparentButtons, 1.0, Owen)
NEEDGAME(com.rockstargames.gtasa)

ON_MOD_LOAD() {
    TransparentButtons::Init();
}
