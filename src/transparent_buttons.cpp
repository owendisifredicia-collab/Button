#include "transparent_buttons.h"
#include <game_sa/Events.h>

namespace TransparentButtons {
namespace {
void OnWidgetsUpdated() {
    // Stage 1 diagnostic: prove the AML-PSDK widget event can be registered
    // and called without touching CTouchInterface or any CWidget memory.
}
}

void Init() {
    Events::updateWidgetsEvent += OnWidgetsUpdated;
}
} // namespace TransparentButtons
