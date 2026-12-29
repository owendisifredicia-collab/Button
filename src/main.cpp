#include <mod/amlmod.h>
#include <plugin-sdk/game_sa/Events.h>
#include <plugin-sdk/game_sa/other/Widgets.h>

#include "transparent_buttons.h"

MYMOD(owen.transparentbuttons, TransparentButtons, 1.0, Owen)
NEEDGAME(com.rockstargames.gtasa)

ON_MOD_LOAD() {
    TransparentButtons::Init();
}
